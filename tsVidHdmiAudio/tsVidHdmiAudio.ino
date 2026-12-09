#include <Arduino.h>
#include "hardware/vreg.h"
#include "hardware/clocks.h"
#include "hardware/resets.h"
#include "hardware/dma.h"
#include "hardware/irq.h"
#include "hardware/structs/hstx_ctrl.h"
#include "hardware/structs/hstx_fifo.h"
#include "hardware/structs/bus_ctrl.h"
#include <hardware/structs/powman.h>
#include <hardware/regs/powman.h>
#include <math.h>
#include "dvi_frame.h"
#include "hdmi_packet.h"
#include <stdint.h>
#include <string.h>
#include "vidDefs.h"


extern unsigned char gVidMode;
extern unsigned char gDfRam[16384];
extern unsigned char gBorderColor;
extern unsigned char gTsCol64Ink;
extern unsigned short gFlashCtr;
extern unsigned char gFlashMask;
extern bool gUlaActive;

void testMain(void);

// ----------------------------------------------------------------------------
// Board Pin Configuration
// ----------------------------------------------------------------------------
#define FIRST_HSTX_PIN 12
static const int8_t hstx_lane[8]  = { -1, -1, 0, 0, 1, 1, 2, 2 };
static const bool   hstx_minus[8] = { true, false, true, false, true, false, true, false };

// 1. Add these globals near your video state
static volatile uint32_t max_render_us = 0;
static volatile uint32_t last_render_us = 0;

// ----------------------------------------------------------------------------
// 32-line Circular Scanline Ring Buffer (XRGB8888: 0x00RRGGBB)
// ----------------------------------------------------------------------------
#define RING_LINES 32
static uint32_t line_ring[RING_LINES][H_ACTIVE];

// Keep static blanking command lists in SRAM (not Flash)
static uint32_t ram_blank[count_of(line_blank)];
static uint32_t ram_vsync[count_of(line_vsync)];
static uint32_t ram_active[count_of(line_active)];

static dma_block_t blocks[DVI_BLOCKS] __attribute__((aligned(16)));
static const dma_block_t *list_start = blocks;

static int dvi_control_channel = -1;
static int dvi_data_channel = -1;
static volatile uint32_t frame_count = 0;
static volatile bool clocks_ready = false;

// ----------------------------------------------------------------------------
// User Software Line Renderer (y_240: 0..239, buf: 640 words of 0x00RRGGBB)
// ----------------------------------------------------------------------------
static void __not_in_flash_func(render_scanline)(uint16_t y_240, uint32_t *buf) {
    uint32_t t0 = time_us_32();

    // uint8_t g = (uint8_t)((y_240 * 273) >> 8);
    // for (uint x = 0; x < MODE_H_ACTIVE_PIXELS; ++x) {
    //     uint8_t r = (uint8_t)((x * 102) >> 8);
    //     uint8_t b = (uint8_t)(r ^ g);
    //     buf[x] = ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
    // }

    if (y_240 == 0){
        if (gFlashCtr == 31){
            gFlashMask ^= 1;
            gFlashCtr = 0;
        } else {
            gFlashCtr += 1;
        }
    }

// top border
    if (y_240 < 24){
        vidDoTopBottBorder(buf);
        goto rsExit;
        return;
    }

// active video lines
    if (y_240 < 216){
        switch (gVidMode) {
        case VID_32DF1:
            vid32Df1(y_240, buf);
            break;
        case VID_32DF2:
            vid32Df2(y_240, buf);
            break;
        case VID_HIRES:
            vid32HiRes(y_240, buf);
            break;
        case VID_QCOLOR:
            break;
        case VID_80C:
            vid80C(y_240, buf);
            break;
        case VID_64:
            vid64(y_240, buf);
            break;
        case VID_64A:
            vid64A(y_240, buf);
            break;
        default:
            vid32Df1(y_240, buf);
            break;
        }
        goto rsExit;
        return;
    }

// bottom border
    vidDoTopBottBorder(buf);

rsExit:
    uint32_t dt = time_us_32() - t0;
    last_render_us = dt;
    if (dt > max_render_us) {
        max_render_us = dt;
    }


}


// Maps 480p scanline y (0..479) to line-doubled 240p ring buffer row (y / 2)
static uint32_t row_addr_240(unsigned y) {
    return (uint32_t)line_ring[(y >> 1) & (RING_LINES - 1)];
}

// ----------------------------------------------------------------------------
// Clocks & HSTX Hardware Setup
// ----------------------------------------------------------------------------
static void clocks_start(void) {
    vreg_set_voltage(VREG_VOLTAGE_1_15);
    delay(10);
    set_sys_clock_khz(252000, true);
    clock_configure(clk_hstx, 0, CLOCKS_CLK_HSTX_CTRL_AUXSRC_VALUE_CLK_SYS,
                    clock_get_hz(clk_sys), clock_get_hz(clk_sys) / 2);
}

static void hstx_start(void) {
    reset_block_num(RESET_HSTX);
    unreset_block_num_wait_blocking(RESET_HSTX);

    hstx_ctrl_hw->expand_tmds =
        (7u  << HSTX_CTRL_EXPAND_TMDS_L2_NBITS_LSB) | (16u << HSTX_CTRL_EXPAND_TMDS_L2_ROT_LSB) |
        (7u  << HSTX_CTRL_EXPAND_TMDS_L1_NBITS_LSB) | (8u  << HSTX_CTRL_EXPAND_TMDS_L1_ROT_LSB)  |
        (7u  << HSTX_CTRL_EXPAND_TMDS_L0_NBITS_LSB) | (0u  << HSTX_CTRL_EXPAND_TMDS_L0_ROT_LSB);

    hstx_ctrl_hw->expand_shift =
        (1u << HSTX_CTRL_EXPAND_SHIFT_ENC_N_SHIFTS_LSB) |
        (0u << HSTX_CTRL_EXPAND_SHIFT_ENC_SHIFT_LSB)    |
        (1u << HSTX_CTRL_EXPAND_SHIFT_RAW_N_SHIFTS_LSB) |
        (0u << HSTX_CTRL_EXPAND_SHIFT_RAW_SHIFT_LSB);

    hstx_ctrl_hw->csr = 0;
    hstx_ctrl_hw->csr = HSTX_CTRL_CSR_EXPAND_EN_BITS |
                        (5u << HSTX_CTRL_CSR_CLKDIV_LSB) |
                        (5u << HSTX_CTRL_CSR_N_SHIFTS_LSB) |
                        (2u << HSTX_CTRL_CSR_SHIFT_LSB) |
                        HSTX_CTRL_CSR_EN_BITS;

    for (unsigned bit = 0; bit < 8; bit++) {
        int lane = hstx_lane[bit];
        uint32_t config = lane < 0 ? HSTX_CTRL_BIT0_CLK_BITS
                                   : ((uint32_t)(lane * 10) << HSTX_CTRL_BIT0_SEL_P_LSB) |
                                     ((uint32_t)(lane * 10 + 1) << HSTX_CTRL_BIT0_SEL_N_LSB);
        if (hstx_minus[bit])
            config |= HSTX_CTRL_BIT0_INV_BITS;
        hstx_ctrl_hw->bit[bit] = config;
    }

    for (uint pin = FIRST_HSTX_PIN; pin < FIRST_HSTX_PIN + 8; pin++) {
        gpio_set_function(pin, GPIO_FUNC_HSTX);
    }
}

// ----------------------------------------------------------------------------
// Core 0: System Clocks & Z80 / TS2068 Bus
// ----------------------------------------------------------------------------
void setup() {
    clocks_start();
    clocks_ready = true;
    Serial.begin(115200);
}

void loop() {
    // Your Z80 / FPGA / TS2068 bus logic runs here cleanly on Core 0
    testMain();
}

// ----------------------------------------------------------------------------
// Core 1: Zero-Interrupt Video Engine
// ----------------------------------------------------------------------------
void setup1() {
    while (!clocks_ready) {
        tight_loop_contents();
    }

    hstx_start();

    // Copy static DVI blanking command lists into SRAM
    for (unsigned i = 0; i < count_of(line_blank); i++)  ram_blank[i]  = line_blank[i];
    for (unsigned i = 0; i < count_of(line_vsync); i++)  ram_vsync[i]  = line_vsync[i];
    for (unsigned i = 0; i < count_of(line_active); i++) ram_active[i] = line_active[i];

    // Pre-fill initial 24 lines of 240p video (y = 0..23)
    for (uint y = 0; y < 24; ++y) {
        render_scanline(y, line_ring[y]);
    }

    uint control = dma_claim_unused_channel(true);
    uint data = dma_claim_unused_channel(true);
    dvi_control_channel = control;
    dvi_data_channel = data;

    // All DMA transfers are completely quiet (ZERO interrupts!)
    dma_channel_config d = dma_channel_get_default_config(data);
    channel_config_set_dreq(&d, DREQ_HSTX);
    channel_config_set_chain_to(&d, control);
    channel_config_set_high_priority(&d, true);
    channel_config_set_irq_quiet(&d, true);

    dma_channel_config restart = dma_channel_get_default_config(data);
    channel_config_set_read_increment(&restart, false);
    channel_config_set_high_priority(&restart, true);

    dvi_addrs_t addrs = {
        .data_ctrl    = d.ctrl,
        .fifo         = (uint32_t)&hstx_fifo_hw->fifo,
        .blank        = (uint32_t)ram_blank,
        .vsync        = (uint32_t)ram_vsync,
        .active       = (uint32_t)ram_active,
        .restart_ctrl = restart.ctrl,
        .restart_reg  = (uint32_t)&dma_hw->ch[control].al3_read_addr_trig,
        .list_ptr     = (uint32_t)&list_start,
        .row_words    = H_ACTIVE,
        .pixel_ctrl   = d.ctrl,
    };

    // Pure DVI control block list (no Data Islands, no audio packets)
    dvi_build(blocks, &addrs, row_addr_240);

    dma_channel_config c = dma_channel_get_default_config(control);
    channel_config_set_transfer_data_size(&c, DMA_SIZE_32);
    channel_config_set_read_increment(&c, true);
    channel_config_set_write_increment(&c, true);
    channel_config_set_ring(&c, true, 4);
    dma_channel_configure(control, &c, &dma_hw->ch[data].al3_ctrl, blocks, 4, false);

    dma_channel_start(control);
}

void __not_in_flash_func(loop1)() {
    const unsigned blank = V_TOTAL - V_ACTIVE; // 45
    uint next_y240 = 24; // Lines 0..23 were pre-filled in setup1()

    // Stay inside SRAM forever (never exit to Arduino's Flash yield wrapper)
    while (true) {
        // Read current 480p scanline (0..524) directly from DMA control pointer
        unsigned next = ((uint32_t)dma_hw->ch[dvi_control_channel].read_addr - (uint32_t)blocks) >> 4;
        unsigned line = next < blank ? next
                      : next < DVI_BLOCKS - 1 ? blank + ((next - blank) >> 1)
                      : 0;

        // Current 240p scanline being displayed (0 during VBlank)
        uint beam_y240 = (line < blank) ? 0 : ((line - blank) >> 1);

        // How many lines are currently buffered ahead of the beam
        uint ahead = (next_y240 + (V_ACTIVE / 2) - beam_y240) % (V_ACTIVE / 2);

        // Keep 24 lines buffered ahead of the beam (out of 32-line ring, leaving 8 behind)
        if (ahead < 24) {
            render_scanline(next_y240, line_ring[next_y240 & (RING_LINES - 1)]);
            next_y240++;
            if (next_y240 >= (V_ACTIVE / 2)) {
                next_y240 = 0;
                frame_count++;
            }
        }
    }
}


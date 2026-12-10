#include <Arduino.h>
#include "hardware/vreg.h"
#include "hardware/clocks.h"
#include "hardware/resets.h"
#include "hardware/dma.h"
#include "hardware/irq.h"
#include "hardware/structs/hstx_ctrl.h"
#include "hardware/structs/hstx_fifo.h"
#include "hardware/structs/m33.h"
#include "hardware/structs/timer.h"
#include <Wire.h>
#include "dvi_frame.h"
#include "hdmi_packet.h"
#include <stdint.h>
#include <string.h>
#include "vidDefs.h"
#define AY_TABLE __not_in_flash("ay")
#include "ay.h"

// 640 x 480 at 60 Hz HDMI from HSTX, with sound in data islands.
//
// Core 0 runs the video and USB; core 1 watches the TS2068 bus with interrupts off
// (busSnoop.c), so nothing can make it miss a write. Video runs in the per-line DMA
// interrupt at top priority, so USB and the serial menu can't hold it up. Each time,
// it brings two things up to date ahead of DMA:
//   - the line's blanking command list (its "slot"), which carries that line's data
//     island: an audio packet, an InfoFrame, clock regeneration, or a null packet;
//   - the 240-line picture, rendered one TS line at a time into a ring of line buffers
//     that DMA sends twice each (line doubling).
// Pixels are RGB332, one byte each: a line is 640 bytes, a quarter of RGB888.
// Packets that never change are encoded once at start-up; per line, only an audio
// packet is encoded, by table (hdmi_packet.h, the _fast functions).

extern unsigned char gVidMode;
extern bool gUlaActive;
extern unsigned short gFlashCtr;
extern unsigned char gFlashMask;

void testMain(void);

#define FIRST_HSTX_PIN 12
static const int8_t hstx_lane[8]  = { -1, -1, 0, 0, 1, 1, 2, 2 };
static const bool   hstx_minus[8] = { true, false, true, false, true, false, true, false };

// ---------------------------------------------------------------- picture
// 240 = 6 x 40, so each TS line always lands in the same buffer: line y in y % 40.
#define RING_LINES 40
#define LINE_WORDS (H_ACTIVE / 2)   // RGB565, two pixels a word
#define RENDER_AHEAD 24
static uint32_t line_ring[RING_LINES][LINE_WORDS];

// ---------------------------------------------------------------- HDMI
static uint32_t hdmi_slots[HDMI_SLOTS][HDMI_SLOT_WORDS];
static dma_block_t blocks[DVI_BLOCKS] __attribute__((aligned(16)));
static const dma_block_t *list_start = blocks;
static int dvi_control_channel = -1;
static volatile bool clocks_ready = false;

// Islands encoded once: [0] for ordinary lines, [1] for the two vsync lines.
static uint32_t isl_null[2][HDMI_ISLAND_WORDS];
static uint32_t isl_avi[HDMI_ISLAND_WORDS], isl_ainfo[HDMI_ISLAND_WORDS], isl_acr[HDMI_ISLAND_WORDS];
static uint32_t isl_audio[HDMI_ISLAND_WORDS];

// Audio: 48 kHz over 525 lines a frame at 60 Hz is 32/21 samples a line, exactly 800 a
// frame. gAudioPack is the fewest samples worth a packet: 1 sends a packet on almost every
// line (1 or 2 samples, as the bring-up demo), 4 packs four samples and sends a packet on
// about one line in three.
volatile uint8_t gAudioSource = 3;   // 0 silence, 1 1 kHz test tone, 2 hdmiAudioPush() ring,
                                     // 3 the 2068's beeper and AY
volatile uint8_t gAudioPack = 1;
static unsigned audio_credit, iec_frame, tone_phase;
static int16_t tone_wave[48];

// Samples from core 0 (e.g. AY or beeper emulation) for source 2. Single producer,
// single consumer. Push at 48 kHz on average; when it runs dry, silence goes out.
#define AUDIO_RING 1024
static int16_t audio_ring[AUDIO_RING][2];
static volatile uint32_t audio_wr, audio_rd;
volatile uint32_t gAudioUnderruns;

bool hdmiAudioPush(int16_t l, int16_t r) {
    uint32_t w = audio_wr;
    if (w - audio_rd >= AUDIO_RING)
        return false;
    audio_ring[w % AUDIO_RING][0] = l;
    audio_ring[w % AUDIO_RING][1] = r;
    __dmb();
    audio_wr = w + 1;
    return true;
}

// ---- the 2068's sound: beeper and AY
// busSnoop.c (core 1) queues each change of port FE's speaker and MIC bits, and each
// AY register write, with the microsecond timer. Each 48 kHz sample covers a 20.83 us
// window (125 units of 1/6 us), taken BEEP_DELAY_US behind real time so everything in
// the window has arrived. Timer and audio clock run from the same crystal, so the
// delay stays fixed.
//   - Beeper: the average level over the window. Speaker counts 4, MIC 1, as their
//     resistors weight them.
//   - AY: register writes up to the window's end are applied, then ay.h makes the
//     sample.
// The two are mixed and high-passed at about 30 Hz, which takes the DC out as the
// 2068's output capacitor does.
#define BEEP_RING 1024
#define BEEP_DELAY_US 3000
#define BEEP_AMPLITUDE 7000.0f
#define AY_RING 1024
#define AY_GAIN 0.7f                   // three channels at full volume: about 21000
extern "C" volatile uint32_t gBeepTime[BEEP_RING], gBeepWr, gBeepRd;
extern "C" volatile uint8_t gBeepBits[BEEP_RING];
extern "C" volatile uint32_t gAyTime[AY_RING], gAyWr, gAyRd;
extern "C" volatile uint16_t gAyWrite[AY_RING];
static ay_t ay;
static uint32_t beep_t6;          // window start, in 1/6 us (wraps; compared by difference)
static unsigned beep_level;       // 0..5
static float beep_x1, beep_y1;    // high-pass state
static bool beep_running;

static inline unsigned beep_weight(uint8_t bits) {
    return (bits & 0x10 ? 4 : 0) + (bits & 0x08 ? 1 : 0);
}

static int16_t __not_in_flash_func(beep_sample)(void) {
    if (!beep_running) {
        // Start BEEP_DELAY_US back, dropping changes queued before now.
        beep_running = true;
        gBeepRd = gBeepWr;
        gAyRd = gAyWr;
        ay_reset(&ay);
        beep_t6 = (timer0_hw->timerawl - BEEP_DELAY_US) * 6u;
        beep_x1 = beep_y1 = 0;
    }
    uint32_t end = beep_t6 + 125, t = beep_t6, acc = 0;
    uint32_t r = gBeepRd;
    while (r != gBeepWr) {
        uint32_t et = gBeepTime[r % BEEP_RING] * 6u;
        if ((int32_t)(et - end) >= 0)
            break;
        if ((int32_t)(et - t) > 0) {
            acc += beep_level * (et - t);
            t = et;
        }
        beep_level = beep_weight(gBeepBits[r % BEEP_RING]);
        r++;
    }
    __dmb();
    gBeepRd = r;
    acc += beep_level * (end - t);

    uint32_t a = gAyRd;
    while (a != gAyWr) {
        if ((int32_t)(gAyTime[a % AY_RING] * 6u - end) >= 0)
            break;
        uint16_t w = gAyWrite[a % AY_RING];
        ay_write(&ay, w >> 8, w & 0xff);
        a++;
    }
    __dmb();
    gAyRd = a;

    beep_t6 = end;
    float x = acc * (2.0f * BEEP_AMPLITUDE / (125.0f * 5.0f)) + ay_sample(&ay) * AY_GAIN;
    float y = x - beep_x1 + 0.996f * beep_y1;
    beep_x1 = x;
    beep_y1 = y;
    if (y > 32767.0f) y = 32767.0f;
    if (y < -32768.0f) y = -32768.0f;
    return (int16_t)y;
}

static inline void __not_in_flash_func(next_sample)(int16_t *lr) {
    if (gAudioSource != 3)
        beep_running = false;
    switch (gAudioSource) {
    case 3:
        lr[0] = lr[1] = beep_sample();
        return;
    case 1:
        lr[0] = lr[1] = tone_wave[tone_phase];
        if (++tone_phase == 48) tone_phase = 0;
        return;
    case 2: {
        uint32_t r = audio_rd;
        if (r != audio_wr) {
            lr[0] = audio_ring[r % AUDIO_RING][0];
            lr[1] = audio_ring[r % AUDIO_RING][1];
            __dmb();
            audio_rd = r + 1;
            return;
        }
        gAudioUnderruns++;
    } /* fall through */
    default:
        lr[0] = lr[1] = 0;
    }
}

// The island for one line. InfoFrames once a frame, clock regeneration 7 times a frame,
// audio on the rest (the schedule the bring-up demo plays on real displays).
static const uint32_t *__not_in_flash_func(line_island)(unsigned line) {
    bool vsync = line >= V_FRONT && line < V_FRONT + V_SYNC;
    audio_credit += 32;
    if (line == 0) return isl_avi;
    if (line == 1) return isl_ainfo;
    if (line % 75 == 2) return isl_acr;
    unsigned n = audio_credit / 21;
    if (n < gAudioPack) return isl_null[vsync];
    if (n > 4) n = 4;
    audio_credit -= n * 21;
    int16_t lr[4][2];
    for (unsigned i = 0; i < n; i++)
        next_sample(lr[i]);
    hdmi_packet_t p;
    hdmi_packet_audio_fast(&p, lr, n, iec_frame);
    iec_frame += n;
    if (iec_frame >= 192) iec_frame -= 192;
    hdmi_island_encode_fast(isl_audio, &p, vsync ? 0 : 2);
    return isl_audio;
}

// ---------------------------------------------------------------- statistics
// Cycle counts from core 0's DWT counter, read and cleared by the serial status line.
volatile uint32_t gStatRenderMax, gStatFillMax;   // cycles, worst one line
volatile uint32_t gStatBusy, gStatTotal;          // video cycles working / elapsed, last second
volatile uint32_t gStatSlotLate, gStatRenderLate, gStatFrames;
// Where the output frame is, for PicoVideo's port 20h (VSync and HSync) on core 1: the
// microsecond timer when the line DMA reached line gFrameEpochLine of a new frame.
extern "C" volatile uint32_t gFrameEpochUs, gFrameEpochLine;
volatile uint32_t gFrameEpochUs, gFrameEpochLine;

static inline uint32_t cycles(void) { return m33_hw->dwt_cyccnt; }

// ---------------------------------------------------------------- renderer
static void __not_in_flash_func(render_scanline)(uint16_t y_240, uint32_t *buf) {
    if (y_240 == 0) {
        if (gFlashCtr == 31) {
            gFlashMask ^= 1;
            gFlashCtr = 0;
        } else {
            gFlashCtr += 1;
        }
        vidFrameStart();
    }
    if (y_240 < 24 || y_240 >= 216) {
        vidDoTopBottBorder(buf);
        return;
    }
    switch (gVidMode) {
    case VID_32DF2: vid32Df2(y_240, buf); break;
    case VID_HIRES: vid32HiRes(y_240, buf); break;
    case VID_80C:   vid80C(y_240, buf); break;
    case VID_64:    vid64(y_240, buf); break;
    case VID_64A:   vid64A(y_240, buf); break;
    case VID_QCOLOR: vidQuad(y_240, buf); break;
    case VID_HIRES8: vidHi8(y_240, buf); break;
    default:        vid32Df1(y_240, buf); break;
    }
}

static uint32_t row_addr_240(unsigned y) {
    return (uint32_t)line_ring[(y >> 1) % RING_LINES];
}

// ---------------------------------------------------------------- set-up
static void clocks_start(void) {
    // The card's core runs from an external 1.2 V LDO, so this is a no-op there; it
    // matters on boards that use the on-chip regulator.
    vreg_set_voltage(VREG_VOLTAGE_1_15);
    delay(10);
    set_sys_clock_khz(252000, true);
    clock_configure(clk_hstx, 0, CLOCKS_CLK_HSTX_CTRL_AUXSRC_VALUE_CLK_SYS,
                    clock_get_hz(clk_sys), clock_get_hz(clk_sys) / 2);
}

static void hstx_start(void) {
    reset_block_num(RESET_HSTX);
    unreset_block_num_wait_blocking(RESET_HSTX);

    // RGB565, two pixels a word, first pixel in the low half: blue (5 bits) on lane 0,
    // green (6) on lane 1, red (5) on lane 2. Each lane's top bit is rotated to bit 7.
    hstx_ctrl_hw->expand_tmds =
        4u << HSTX_CTRL_EXPAND_TMDS_L2_NBITS_LSB | 8u  << HSTX_CTRL_EXPAND_TMDS_L2_ROT_LSB |
        5u << HSTX_CTRL_EXPAND_TMDS_L1_NBITS_LSB | 3u  << HSTX_CTRL_EXPAND_TMDS_L1_ROT_LSB |
        4u << HSTX_CTRL_EXPAND_TMDS_L0_NBITS_LSB | 29u << HSTX_CTRL_EXPAND_TMDS_L0_ROT_LSB;
    hstx_ctrl_hw->expand_shift =
        2u << HSTX_CTRL_EXPAND_SHIFT_ENC_N_SHIFTS_LSB |
        16u << HSTX_CTRL_EXPAND_SHIFT_ENC_SHIFT_LSB |
        1u << HSTX_CTRL_EXPAND_SHIFT_RAW_N_SHIFTS_LSB |
        0u << HSTX_CTRL_EXPAND_SHIFT_RAW_SHIFT_LSB;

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
    for (uint pin = FIRST_HSTX_PIN; pin < FIRST_HSTX_PIN + 8; pin++)
        gpio_set_function(pin, GPIO_FUNC_HSTX);
}

static void packets_start(void) {
    hdmi_fast_init();
    hdmi_packet_t p;
    hdmi_packet_null(&p);
    hdmi_island_encode_fast(isl_null[0], &p, 2);
    hdmi_island_encode_fast(isl_null[1], &p, 0);
    hdmi_packet_avi(&p);
    hdmi_island_encode_fast(isl_avi, &p, 2);
    hdmi_packet_audio_info(&p);
    hdmi_island_encode_fast(isl_ainfo, &p, 2);
    hdmi_packet_acr(&p, 6144, 25200);
    hdmi_island_encode_fast(isl_acr, &p, 2);
    // One 1 kHz cycle at 48 kHz, about -9 dBFS, from a quarter wave (no libm).
    static const int16_t q[13] = {0, 1045, 2079, 3090, 4067, 5000, 5878, 6691,
                                  7431, 8090, 8660, 9135, 9511};
    for (unsigned i = 0; i < 48; i++) {
        unsigned k = i % 24;
        int16_t v = k <= 12 ? q[k] : q[24 - k];
        tone_wave[i] = (int16_t)((i < 24 ? v : -v) * 8 / 10);
    }
}

// ---------------------------------------------------------------- core 0: video and USB
void testPoll(void);
extern "C" void busPinsSetup(void);
extern "C" void busMain(void);
static void videoStart(void);
static bool videoPoll(void);

// ---- following the 2068's power
// The card also runs from USB, so it stays up when the 2068 is switched off. Every
// 50 ms, loop() checks the 2068's CPU clock: four checks in a row without it (200 ms)
// and the HDMI pins are let go, so the display sees no signal and can go to standby.
// Four with it and they're driven again. The video keeps running inside, so the
// picture is back at once. Key v makes the output stay on, for testing without a 2068.
extern "C" void busReset(void);
extern "C" {
extern unsigned char gDfRam[16384];
extern uint8_t gHi8[2][HI8_PAGE];
extern unsigned char gTsRegFE, gTsRegFF, gTsRegF4, gUlaEna, gUlaVmode, gUlaAdrReg;
extern unsigned char gBorderColor, gTsCol64Ink;
}
extern "C" void ulaPaletteSave(void);
extern "C" void ulaPaletteReset(void);
volatile bool gHostOn = false;       // the 2068's clock is running
volatile bool gVideoAlwaysOn = false;
static bool output_on = true;

// About 4 us of samples: a dozen or more periods of the 3.5 MHz clock.
static bool host_clock_running(void) {
    const uint32_t bit = 1u << (40 - 32);
    uint32_t first = sio_hw->gpio_hi_in & bit;
    for (unsigned i = 0; i < 256; i++)
        if ((sio_hw->gpio_hi_in & bit) != first)
            return true;
    return false;
}

static void hdmi_output(bool on) {
    if (on == output_on)
        return;
    output_on = on;
    for (uint pin = FIRST_HSTX_PIN; pin < FIRST_HSTX_PIN + 8; pin++)
        gpio_set_function(pin, on ? GPIO_FUNC_HSTX : GPIO_FUNC_NULL);
}

static void host_power_poll(void) {
    static uint32_t last_ms;
    static unsigned run, stop;
    uint32_t now = millis();
    if (now - last_ms < 50)
        return;
    last_ms = now;
    if (host_clock_running()) {
        stop = 0;
        if (run < 4 && ++run == 4)
            gHostOn = true;
    } else {
        run = 0;
        if (stop < 4 && ++stop == 4 && gHostOn) {
            // Switched off: forget its screen and settings, as its own RAM and
            // ULA do, so power-up starts clean.
            gHostOn = false;
            busReset();
            memset(gDfRam, 0, sizeof gDfRam);
            memset(gHi8, 0, sizeof gHi8);
            gTsRegFE = 7;
            gTsRegFF = 0;
            gTsRegF4 = 0;
            gUlaEna = gUlaVmode = gUlaAdrReg = 0;
            gUlaActive = false;
            gVidMode = 0;
            gBorderColor = 7 << 3;
            gTsCol64Ink = 0;
            ulaPaletteReset();
        }
    }
    hdmi_output(gHostOn || gVideoAlwaysOn);
}

// ---------------------------------------------------------------- settings
// Kept in the card's I2C EEPROM (a 24C32 at 50h on I2C1, GPIO42/43), so they survive
// power-off without writing the RP2350's flash, which would stop the video. Our bytes
// sit at the top of it: 'G', gamma x 10, 'N', the normal colours' level. A change is
// written once it has stood for 2 s, so holding a key or a program stepping through
// values writes once.
extern "C" volatile uint8_t gGamma10, gNormal;
extern "C" bool vidGammaApply(void);
#define SETTINGS_I2C 0x50
#define SETTINGS_ADR 0x0FF0
static bool settings_found;           // the EEPROM answered at start-up
static bool settings_pending;
static uint32_t settings_changed_ms;

static bool eeprom_read(uint16_t adr, uint8_t *buf, unsigned n) {
    Wire1.beginTransmission(SETTINGS_I2C);
    Wire1.write(adr >> 8);
    Wire1.write(adr & 0xff);
    if (Wire1.endTransmission(false) != 0)
        return false;
    if (Wire1.requestFrom(SETTINGS_I2C, n) != n)
        return false;
    for (unsigned i = 0; i < n; i++)
        buf[i] = Wire1.read();
    return true;
}

static bool eeprom_write(uint16_t adr, const uint8_t *buf, unsigned n) {   // one page
    Wire1.beginTransmission(SETTINGS_I2C);
    Wire1.write(adr >> 8);
    Wire1.write(adr & 0xff);
    Wire1.write(buf, n);
    return Wire1.endTransmission() == 0;
}

static void settings_load(void) {
    Wire1.setSDA(42);
    Wire1.setSCL(43);
    Wire1.setClock(100000);
    Wire1.begin();
    uint8_t b[4];
    settings_found = eeprom_read(SETTINGS_ADR, b, 4);
    if (settings_found && b[0] == 'G' && b[1] >= GAMMA10_MIN && b[1] <= GAMMA10_MAX)
        gGamma10 = b[1];
    if (settings_found && b[2] == 'N')
        gNormal = b[3];
    vidGammaApply();
}

static void settings_poll(void) {
    if (vidGammaApply()) {
        settings_pending = true;
        settings_changed_ms = millis();
    }
    if (settings_pending && millis() - settings_changed_ms >= 2000) {
        settings_pending = false;
        const uint8_t b[4] = {'G', gGamma10, 'N', gNormal};
        if (settings_found && !eeprom_write(SETTINGS_ADR, b, 4))
            Serial.println("settings: EEPROM write failed");
    }
}

bool settingsFound(void) { return settings_found; }

void setup() {
    clocks_start();
    clocks_ready = true;
    Serial.begin(115200);
    ulaPaletteSave();
    settings_load();
    videoStart();
    hdmi_output(false);   // until the 2068's clock is seen
}

void loop() {
    host_power_poll();
    settings_poll();
    testPoll();   // USB menu and status line. Video runs in the line interrupt.
}

// ---------------------------------------------------------------- core 1: the TS2068 bus
void setup1() {
    while (!clocks_ready)
        tight_loop_contents();
    busPinsSetup();
}

void __not_in_flash_func(loop1)() {
    (void)save_and_disable_interrupts();
    busMain();   // never returns
}

// ---------------------------------------------------------------- video engine
static unsigned hdmi_next_line;
static int dvi_data_channel = -1;

static void __not_in_flash_func(video_line_irq)(void) {
    dma_hw->ints0 = 1u << dvi_data_channel;
    while (videoPoll())
        ;
}

static void videoStart() {
    m33_hw->demcr |= M33_DEMCR_TRCENA_BITS;
    m33_hw->dwt_ctrl |= M33_DWT_CTRL_CYCCNTENA_BITS;

    hstx_start();
    packets_start();

    for (unsigned y = 0; y < RENDER_AHEAD; y++)
        render_scanline(y, line_ring[y % RING_LINES]);
    for (unsigned line = 0; line < HDMI_SLOTS; line++)
        hdmi_line_build_island(hdmi_slots[line], line, line_island(line));
    hdmi_next_line = HDMI_SLOTS;

    uint control = dma_claim_unused_channel(true);
    uint data = dma_claim_unused_channel(true);
    dvi_control_channel = control;

    // Each line's slot raises DMA_IRQ_0 as it finishes loading the FIFO; the handler
    // does whatever video work is due. At top priority it preempts USB and anything else
    // on core 0, so a slow USB call can't make a line late.
    dma_channel_config d = dma_channel_get_default_config(data);
    channel_config_set_dreq(&d, DREQ_HSTX);
    channel_config_set_chain_to(&d, control);
    channel_config_set_high_priority(&d, true);
    channel_config_set_irq_quiet(&d, true);

    dma_channel_config restart = dma_channel_get_default_config(data);
    channel_config_set_read_increment(&restart, false);
    channel_config_set_high_priority(&restart, true);

    dvi_addrs_t addrs = {
        .data_ctrl    = channel_config_get_ctrl_value(&d),
        .fifo         = (uint32_t)&hstx_fifo_hw->fifo,
        .blank        = 0, .vsync = 0, .active = 0,   // unused: HDMI lines use slots
        .restart_ctrl = channel_config_get_ctrl_value(&restart),
        .restart_reg  = (uint32_t)&dma_hw->ch[control].al3_read_addr_trig,
        .list_ptr     = (uint32_t)&list_start,
        .row_words    = LINE_WORDS,
        .pixel_ctrl   = channel_config_get_ctrl_value(&d),
    };
    dma_channel_config slot = d;
    channel_config_set_irq_quiet(&slot, false);
    hdmi_build(blocks, &addrs, (uint32_t)hdmi_slots, channel_config_get_ctrl_value(&slot),
               row_addr_240, HDMI_ALL);
    dvi_data_channel = data;
    dma_channel_set_irq0_enabled(data, true);
    irq_set_exclusive_handler(DMA_IRQ_0, video_line_irq);
    irq_set_priority(DMA_IRQ_0, 0);
    irq_set_enabled(DMA_IRQ_0, true);

    dma_channel_config c = dma_channel_get_default_config(control);
    channel_config_set_transfer_data_size(&c, DMA_SIZE_32);
    channel_config_set_read_increment(&c, true);
    channel_config_set_write_increment(&c, true);
    channel_config_set_ring(&c, true, 4);
    dma_channel_configure(control, &c, &dma_hw->ch[data].al3_ctrl, blocks, 4, false);
    dma_channel_start(control);
}

// One piece of video work, if any is due: returns whether it did something.
static bool __not_in_flash_func(videoPoll)() {
    const unsigned blank = V_TOTAL - V_ACTIVE;   // 45
    static unsigned next_y240 = RENDER_AHEAD;
    static uint32_t busy = 0, second_start = 0, last_frame_line = 0;
    static uint32_t sys_hz = 0;
    if (!sys_hz) {
        sys_hz = clock_get_hz(clk_sys);
        second_start = cycles();
    }

    {
        unsigned next = ((uint32_t)dma_hw->ch[dvi_control_channel].read_addr - (uint32_t)blocks) /
                        sizeof(dma_block_t);
        unsigned line = next < blank ? next
                      : next < DVI_BLOCKS - 1 ? blank + (next - blank) / 2 : 0;

        // 1. Blanking slots, up to 8 lines ahead (a slot is reused 15 lines on).
        if ((hdmi_next_line + V_TOTAL - line) % V_TOTAL > V_TOTAL / 2) {
            gStatSlotLate++;
            hdmi_next_line = (line + 1) % V_TOTAL;
        }
        if ((hdmi_next_line + V_TOTAL - line) % V_TOTAL <= 8) {
            uint32_t t0 = cycles();
            hdmi_line_build_island(hdmi_slots[hdmi_next_line % HDMI_SLOTS], hdmi_next_line,
                                   line_island(hdmi_next_line));
            if (++hdmi_next_line == V_TOTAL) hdmi_next_line = 0;
            uint32_t dt = cycles() - t0;
            busy += dt;
            if (dt > gStatFillMax) gStatFillMax = dt;
            return true;   // slots first: they are on the tighter deadline
        }

        // 2. Picture lines, up to RENDER_AHEAD ahead of the one DMA is on.
        unsigned beam = line < blank ? 0 : (line - blank) >> 1;
        if (line < last_frame_line) {
            gStatFrames++;
            gFrameEpochUs = timer0_hw->timerawl;
            gFrameEpochLine = line;
        }
        last_frame_line = line;
        if (line >= blank && next_y240 != 0 && next_y240 <= beam)
            gStatRenderLate++;   // DMA reached a line before it was drawn
        unsigned ahead = (next_y240 + 240 - beam) % 240;
        // After the last line, wait for vertical blank before starting the next frame:
        // the top lines' buffers are still on screen until then.
        bool wait_blank = next_y240 == 0 && line >= blank;
        bool did = false;
        if (ahead < RENDER_AHEAD && !wait_blank) {
            did = true;
            uint32_t t0 = cycles();
            render_scanline(next_y240, line_ring[next_y240 % RING_LINES]);
            uint32_t dt = cycles() - t0;
            busy += dt;
            if (dt > gStatRenderMax) gStatRenderMax = dt;
            if (++next_y240 == 240) next_y240 = 0;
        }

        uint32_t now = cycles();
        if (now - second_start >= sys_hz) {
            gStatBusy = busy;
            gStatTotal = now - second_start;
            busy = 0;
            second_start = now;
        }
        return did;
    }
}

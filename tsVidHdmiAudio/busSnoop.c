// TS2068 bus snooping for the OpenSpand card. Runs on core 1 with interrupts off.
//
// The card only listens: every bus pin stays an input. It watches for the Z80's WR
// strobe and, on each write, reads the address and data straight off the GPIOs (the card
// has no buffers or GAL, unlike PicoVideo):
//   - a memory write to 4000h-7FFFh goes into gDfRam (DF1 at 0, DF2 at 2000h), unless
//     port F4 or a TS-2068 Megabank bank has that chunk paged away from the home bank;
//   - an I/O write to FFh (video mode, 64-column colour), FEh (border and beeper), F4h (paging),
//     FDh/FCh (Megabank), or the ULAplus ports BF3Bh/FF3Bh (with PicoVideo's registers
//     42h-47h) updates the video state;
//   - an I/O write to F5h/F6h (the AY's register select and data) is queued for the
//     AY emulator.
// Port decoding follows PicoVideo 4.6's busMain.c.
//
// Pins (card rev 0.2, pins.h): D0-D7 GPIO0-7, A0-A3 GPIO8-11, A15..A4 GPIO20-31
// (reversed: one RBIT recovers them), MREQ 33, IORQ 34, RD 35, WR 36, RESET 37, M1 38.
// The bus is 5 V: GPIO0-39 are 5 V tolerant with the pad powered and no pull-up.

#include <Arduino.h>
#include "hardware/gpio.h"
#include "hardware/structs/sio.h"
#include "hardware/structs/timer.h"
#include "hardware/sync.h"
#include "vidDefs.h"

extern unsigned char gDfRam[16384];
extern unsigned char gVidMode, gBorderColor, gTsCol64Ink;
extern unsigned char gTsRegFE, gTsRegFF, gTsRegF4;
extern unsigned char gUlaEna, gUlaVmode, gUlaAdrReg;
extern bool gUlaActive;
extern unsigned char speccyBlack, biColor[4], vgaFont[2048];
extern unsigned int gfontIndex;
extern volatile bool gPaletteDirty;
void writeUlaColor(uint16_t colorVal, uint8_t colorAdr);

#define HI(gpio) (1u << ((gpio) - 32))
#define MREQ_HI HI(33)
#define IORQ_HI HI(34)
#define RD_HI   HI(35)
#define WR_HI   HI(36)
#define RST_HI  HI(37)
#define M1_HI   HI(38)

// Counts and a log of I/O writes, for bring-up over USB. Written here, read by core 0.
volatile uint32_t gBusWrites, gBusScreenWrites, gBusIoWrites;
#define IO_LOG 32
volatile uint32_t gBusIoLog[IO_LOG];   // port << 8 | data
volatile uint32_t gBusIoLogN;

// Beeper: each change of port FE's speaker (bit 4) or MIC (bit 3) bit, stamped with
// the microsecond timer, for the audio code on core 0 to turn into samples. Single
// producer (here), single consumer; when it's full, changes are dropped.
#define BEEP_RING 1024
volatile uint32_t gBeepTime[BEEP_RING];
volatile uint8_t gBeepBits[BEEP_RING];
volatile uint32_t gBeepWr, gBeepRd, gBeepEvents;

static inline __attribute__((always_inline)) void beepChange(uint8_t bits) {
    uint32_t w = gBeepWr;
    gBeepEvents++;
    if (w - gBeepRd >= BEEP_RING)
        return;
    gBeepTime[w % BEEP_RING] = timer0_hw->timerawl;
    gBeepBits[w % BEEP_RING] = bits;
    __dmb();
    gBeepWr = w + 1;
}

// AY: each register write (OUT F5h selects the register, OUT F6h writes it), stamped the
// same way, for the AY emulator on core 0.
#define AY_RING 1024
volatile uint32_t gAyTime[AY_RING];
volatile uint16_t gAyWrite[AY_RING];   // register << 8 | value
volatile uint32_t gAyWr, gAyRd, gAyWrites;
static uint8_t ayReg;
#define BUS_CLK_PIN 40

static inline __attribute__((always_inline)) void ayWrite(uint8_t data) {
    uint32_t w = gAyWr;
    gAyWrites++;
    if (w - gAyRd >= AY_RING)
        return;
    gAyTime[w % AY_RING] = timer0_hw->timerawl;
    gAyWrite[w % AY_RING] = (uint16_t)(ayReg << 8 | data);
    __dmb();
    gAyWr = w + 1;
}

static unsigned char mbReg, mbOwn2, mbOwn3;

// PicoVideo register $43: while non-zero, writes to DF1's addresses (4000h-5FFFh) go to
// DF2 in the screen copy instead, so a program can fill 64 columns' second half
// without moving BASIC out of DF2's memory. The 2068's own RAM still gets them at DF1.
static unsigned char memMirror;
#define MB_OWNED(own) ((unsigned char)((own) - 1) < 253)

void busPinsSetup(void) {
    static const uint8_t pins[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
                                   20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
                                   32, 33, 34, 35, 36, 37, 38, 39};
    for (unsigned i = 0; i < sizeof pins; i++) {
        gpio_init(pins[i]);              // input, and clears the pad's isolation
        gpio_disable_pulls(pins[i]);     // no pull-up into a 5 V bus
    }
    // CLK, watched by core 0 to tell whether the 2068 is on. The pull-down keeps it
    // low, not floating, when the 2068 is off.
    gpio_init(BUS_CLK_PIN);
    gpio_pull_down(BUS_CLK_PIN);
}

// Called by core 0 once the 2068 has stopped, so its next power-up starts from the
// state a reset gives. Core 1 is idle then, waiting for a write.
void busReset(void) {
    mbReg = mbOwn2 = mbOwn3 = 0;
    ayReg = 0;
    memMirror = 0;
    gfontIndex = 0;
}

static inline __attribute__((always_inline)) uint32_t rbit(uint32_t x) {
    uint32_t r;
    __asm__("rbit %0, %1" : "=r"(r) : "r"(x));
    return r;
}

static inline __attribute__((always_inline)) void updateMode(void) {
    gBorderColor = (unsigned char)((gTsRegFE & 7) << 3);
    gTsCol64Ink = (unsigned char)(((~gTsRegFF) & 0x38) | ((gTsRegFF >> 3) & 7));
    gUlaActive = gUlaEna != 0;   // any non-zero value, as PicoVideo
    gVidMode = (gUlaEna && gUlaVmode) ? (gUlaVmode & 0x0f) : (gTsRegFF & 7);
}

static void __not_in_flash_func(ioWrite)(uint32_t adr, uint8_t data) {
    gBusIoLog[gBusIoLogN % IO_LOG] = adr << 8 | data;
    gBusIoLogN++;
    if (adr == ULA_ADR_REG) {
        gUlaAdrReg = data;
        return;
    }
    if (adr == ULA_DAT_REG) {
        // ULAplus registers, then PicoVideo's own from 42h.
        switch (gUlaAdrReg) {
        case 0x40: gUlaEna = data; break;
        case 0x41: gUlaVmode = data; break;
        case 0x42: speccyBlack = data; gPaletteDirty = true; break;   // no bright black
        case 0x43: memMirror = data; break;
        case 0x44: gfontIndex = (gfontIndex & 0xff00) | data; break;  // index, low byte
        case 0x45: gfontIndex = (gfontIndex & 0x00ff) | data << 8; break;  // high byte
        case 0x46:   // the 80-column font, 8 bytes a character; the index moves on
            gfontIndex &= 2047;
            vgaFont[gfontIndex] = data;
            gfontIndex = (gfontIndex + 1) & 2047;
            break;
        case 0x47:   // mode 3's four colours, GGGRRRBB; the index moves on
            gfontIndex &= 3;
            biColor[gfontIndex] = data;
            gfontIndex = (gfontIndex + 1) & 3;
            gPaletteDirty = true;
            break;
        default:
            if (gUlaAdrReg < 0x40) writeUlaColor(data, gUlaAdrReg);
            break;
        }
        updateMode();
        return;
    }
    switch (adr & 0xff) {
    case 0xFF: gTsRegFF = data; break;
    case 0xFE:
        if ((data ^ gTsRegFE) & 0x18)
            beepChange(data & 0x18);
        gTsRegFE = data;
        break;
    case 0xF4: gTsRegF4 = data; break;
    case 0xF5: ayReg = data; return;
    case 0xF6: ayWrite(data); return;
    case 0xFD: mbReg = data; break;
    case 0xFC:
        if (mbReg == 2) mbOwn2 = data;
        if (mbReg == 3) mbOwn3 = data;
        break;
    default: return;
    }
    updateMode();
}

void __not_in_flash_func(busMain)(void) {
    updateMode();
    for (;;) {
        // Wait for WR to go low, seen twice in a row so a glitch doesn't count.
        uint32_t hi;
        do {
            while (sio_hw->gpio_hi_in & WR_HI)
                ;
        } while (sio_hw->gpio_hi_in & WR_HI);
        // Let address and data settle about 100 ns, then read everything.
        busy_wait_at_least_cycles(24);
        uint32_t lo = sio_hw->gpio_in;
        hi = sio_hw->gpio_hi_in;
        uint8_t data = (uint8_t)lo;
        uint32_t adr = (rbit(lo) & 0xfff) << 4 | ((lo >> 8) & 0xf);
        gBusWrites++;

        if (!(hi & MREQ_HI)) {
            if ((adr & 0xc000) == 0x4000) {
                bool chunk3 = adr & 0x2000;
                bool home = chunk3 ? !(gTsRegF4 & 0x08) && !MB_OWNED(mbOwn3)
                                   : !(gTsRegF4 & 0x04) && !MB_OWNED(mbOwn2);
                if (home) {
                    gDfRam[(adr & 0x3fff) | (!chunk3 && memMirror ? 0x2000 : 0)] = data;
                    gBusScreenWrites++;
                }
            }
        } else if (!(hi & IORQ_HI) && (hi & M1_HI)) {
            gBusIoWrites++;
            ioWrite(adr, data);
        }
        __compiler_memory_barrier();
        // Wait for WR to go high again.
        while (!(sio_hw->gpio_hi_in & WR_HI))
            ;
    }
}

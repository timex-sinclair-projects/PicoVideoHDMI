// TS2068 bus snooping for the OpenSpand card. Runs on core 1 with interrupts off.
//
// The card mostly listens. It watches for the Z80's WR strobe and, on each write, reads
// the address and data straight off the GPIOs (the card has no buffers or GAL, unlike
// PicoVideo):
//   - a memory write to 4000h-7FFFh goes into gDfRam (DF1 at 0, DF2 at 2000h), unless
//     port F4 or a TS-2068 Megabank bank has that chunk paged away from the home bank;
//   - an I/O write to FFh (video mode, 64-column colour), FEh (border and beeper), F4h (paging),
//     FDh/FCh (Megabank), or the ULAplus ports BF3Bh/FF3Bh (with PicoVideo's registers
//     42h-47h) updates the video state;
//   - an I/O write to F5h/F6h (the AY's register select and data) is queued for the
//     AY emulator.
// It drives the bus only to answer an IN from PicoVideo's ports, as PicoVideo does:
//   - BF3Bh: the ULAplus register number; FF3Bh: that register's value (see datRead());
//   - 20h: VSync in bit 7 and HSync in bit 6 (both active low), and bit 0 set once
//     anything has been written to port 20h;
//   - 21h: the last byte written to it.
// D0-D7 then drive until RD goes high, and go back to inputs.
// Port decoding follows PicoVideo 4.6's busMain.c.
//
// Pins (card rev 0.2, pins.h): D0-D7 GPIO0-7, A0-A3 GPIO8-11, A15..A4 GPIO20-31
// (reversed: one RBIT recovers them), MREQ 33, IORQ 34, RD 35, WR 36, RESET 37, M1 38.
// The bus is 5 V: GPIO0-39 are 5 V tolerant with the pad powered and no pull-up.

#include <Arduino.h>
#include <string.h>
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
uint16_t readUlaColor(uint8_t colorAdr);
extern volatile uint32_t gFrameEpochUs, gFrameEpochLine;
extern volatile uint8_t gGamma10, gNormal;

#define HI(gpio) (1u << ((gpio) - 32))
#define MREQ_HI HI(33)
#define IORQ_HI HI(34)
#define RD_HI   HI(35)
#define WR_HI   HI(36)
#define RST_HI  HI(37)
#define M1_HI   HI(38)

// Counts and a log of I/O writes, for bring-up over USB. Written here, read by core 0.
volatile uint32_t gBusWrites, gBusScreenWrites, gBusIoWrites, gBusIoReads;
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

static unsigned char mbReg, mbOwn[8];   // Megabank: the selected register, OWN0-OWN7

// PicoVideo register $43: while non-zero, writes to DF1's addresses (4000h-5FFFh) go to
// DF2 in the screen copy instead, so a program can fill 64 columns' second half
// without moving BASIC out of DF2's memory. The 2068's own RAM still gets them at DF1.
static unsigned char memMirror;

// Mode 9, 512 x 192 at one byte a pixel (GGGRRRBB), two pages: see vidDefs.h. Bytes
// reach the page selected by register 51h two ways:
//   - port E0h, at the address set through E1h (low), E2h and E3h (high), which moves
//     on after each byte (PicoVideo reserves E0h-E2h for this mode);
//   - the memory window: while register 52h is n (1-6), a memory write to the 16 KB
//     that starts at register 53h's high byte (00h, 80h or C0h) also goes to part n-1
//     of the page. At 0000h the writes land in the 2068's ROM, where they change
//     nothing, so the 2068 gives up no RAM.
extern uint8_t gHi8[2][HI8_PAGE];
volatile uint8_t gHi8Show;              // register 50h: the page shown
static uint8_t hiShow, hiWrite, hiWin, hiWinBase;   // 50h, 51h, 52h, 53h as written
static uint32_t hiAdr;                  // the next port E0h byte's address in the page
static uint8_t *hiWinPart;              // the window's 16 KB in the page, or 0: off

static inline __attribute__((always_inline)) void hiWinUpdate(void) {
    bool ok = hiWin >= 1 && hiWin <= HI8_PAGE / 16384 &&
              (hiWinBase == 0x00 || hiWinBase == 0x80 || hiWinBase == 0xC0);
    hiWinPart = ok ? &gHi8[hiWrite & 1][(hiWin - 1) * 16384u] : 0;
}

// Ports 20h and 21h: PicoVideo's text port status (set by any write to 20h; nothing
// else uses it) and a test latch.
static unsigned char textStat, testPort;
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
    mbReg = 0;
    memset(mbOwn, 0, sizeof mbOwn);
    hiShow = hiWrite = hiWin = 0;
    hiWinBase = 0;
    hiAdr = 0;
    hiWinPart = 0;
    gHi8Show = 0;
    ayReg = 0;
    memMirror = 0;
    gfontIndex = 0;
    textStat = testPort = 0;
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
        case 0x50: hiShow = data; gHi8Show = data & 1; break;
        case 0x51: hiWrite = data; hiWinUpdate(); break;
        case 0x52: hiWin = data; hiWinUpdate(); break;
        case 0x53: hiWinBase = data; hiWinUpdate(); break;
        case 0x54: gGamma10 = data; break;   // core 0 applies and saves these two
        case 0x55: gNormal = data; break;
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
    case 0xE0:   // mode 9 data, to the page 51h selects; the address moves on
        gHi8[hiWrite & 1][hiAdr] = data;
        if (++hiAdr >= HI8_PAGE) hiAdr = 0;
        return;
    case 0xE1: hiAdr = (hiAdr & 0x3ff00) | data; return;
    case 0xE2: hiAdr = (hiAdr & 0x300ff) | (uint32_t)data << 8; return;
    case 0xE3:
        hiAdr = (hiAdr & 0x0ffff) | (uint32_t)(data & 3) << 16;
        if (hiAdr >= HI8_PAGE) hiAdr = 0;
        return;
    case 0x20: textStat = 1; return;
    case 0x21: testPort = data; return;
    case 0xFD: mbReg = data; break;
    case 0xFC:
        if (mbReg < 8) mbOwn[mbReg] = data;
        break;
    default: return;
    }
    updateMode();
}

// An IN from FF3Bh: the selected register's value, as PicoVideo returns it. Reading the
// font (46h), the quad colours (47h) or the screen copy (48h) moves the index on.
static inline __attribute__((always_inline)) unsigned datRead(void) {
    unsigned reg = gUlaAdrReg, v;
    if (reg < 0x40)
        return readUlaColor(reg) & 0xff;
    switch (reg) {
    case 0x40: return gUlaEna;
    case 0x41: return gUlaVmode;
    case 0x43: return memMirror;
    case 0x50: return hiShow;
    case 0x51: return hiWrite;
    case 0x52: return hiWin;
    case 0x53: return hiWinBase;
    case 0x54: return gGamma10;
    case 0x55: return gNormal;
    case 0x46:
        v = vgaFont[gfontIndex & 2047];
        gfontIndex = ((gfontIndex & 2047) + 1) & 2047;
        return v;
    case 0x47:
        v = biColor[gfontIndex & 3];
        gfontIndex = ((gfontIndex & 3) + 1) & 3;
        return v;
    case 0x48:
        if (gfontIndex >= sizeof gDfRam) gfontIndex = 0;
        v = gDfRam[gfontIndex];
        if (++gfontIndex >= sizeof gDfRam) gfontIndex = 0;
        return v;
    case 0x7F: return SOFTWARE_VER;
    }
    return 0xFF;
}

// Port 20h's sync bits. PicoVideo reads its own VGA sync pins; here they're worked out
// from the HDMI timing (the same 640 x 480 at 60 Hz, both syncs active low), counting
// from the start of the frame the line DMA last reported. Good to about a microsecond.
static inline __attribute__((always_inline)) unsigned syncBits(void) {
    const uint32_t line_ns = 31746;            // 800 pixels at 25.2 MHz
    uint32_t ns = (timer0_hw->timerawl - gFrameEpochUs) * 1000u;
    uint32_t line = (gFrameEpochLine + ns / line_ns) % 525;
    uint32_t px = (ns % line_ns) * 252u / 10000u;   // pixel within the line
    unsigned v = 0xC0;
    if (line == 10 || line == 11)              // V_FRONT, V_SYNC
        v &= ~0x80u;
    if (px >= 16 && px < 16 + 96)              // H_FRONT, H_SYNC
        v &= ~0x40u;
    return v;
}

// An IN cycle (IORQ and RD low, M1 high): answer it if it's one of PicoVideo's ports.
static void __not_in_flash_func(ioRead)(void) {
    uint32_t lo = sio_hw->gpio_in;
    uint32_t adr = (rbit(lo) & 0xfff) << 4 | ((lo >> 8) & 0xf);
    int v = -1;
    if (adr == ULA_ADR_REG) v = gUlaAdrReg;
    else if (adr == ULA_DAT_REG) v = (int)datRead();
    else if ((adr & 0xff) == 0x20) v = (int)(syncBits() | textStat);
    else if ((adr & 0xff) == 0x21) v = testPort;
    if (v >= 0) {
        sio_hw->gpio_clr = 0xff;
        sio_hw->gpio_set = (uint32_t)v;
        sio_hw->gpio_oe_set = 0xff;
        // Drive until RD goes high: under a microsecond. The limit (about 4 us) is
        // only so a 2068 switched off in mid-cycle can't leave the bus driven.
        for (unsigned n = 0; n < 1000 && !(sio_hw->gpio_hi_in & RD_HI); n++)
            ;
        sio_hw->gpio_oe_clr = 0xff;
        gBusIoReads++;
    }
    // Wait for the end of the cycle, so it isn't seen twice.
    for (unsigned n = 0; n < 1000 && !(sio_hw->gpio_hi_in & IORQ_HI); n++)
        ;
}

void __not_in_flash_func(busMain)(void) {
    updateMode();
    for (;;) {
        // Wait for WR to go low, seen twice in a row so a glitch doesn't count, and
        // answer any IN to our ports on the way.
        uint32_t hi;
        for (;;) {
            hi = sio_hw->gpio_hi_in;
            if (!(hi & WR_HI)) {
                if (!(sio_hw->gpio_hi_in & WR_HI))
                    break;
            } else if ((hi & (IORQ_HI | RD_HI | M1_HI)) == M1_HI &&
                       (sio_hw->gpio_hi_in & (IORQ_HI | RD_HI | M1_HI)) == M1_HI) {
                ioRead();
            }
        }
        // Let address and data settle about 100 ns, then read everything.
        busy_wait_at_least_cycles(24);
        uint32_t lo = sio_hw->gpio_in;
        hi = sio_hw->gpio_hi_in;
        uint8_t data = (uint8_t)lo;
        uint32_t adr = (rbit(lo) & 0xfff) << 4 | ((lo >> 8) & 0xf);
        gBusWrites++;

        if (!(hi & MREQ_HI)) {
            // Is the chunk (8 KB) the 2068's own, not paged to the dock, EXROM or a
            // Megabank bank?
            unsigned chunk = adr >> 13;
            bool home = !(gTsRegF4 & (1u << chunk)) && !MB_OWNED(mbOwn[chunk]);
            if (hiWinPart && (adr >> 8 & 0xc0) == hiWinBase) {
                if (home)
                    hiWinPart[adr & 0x3fff] = data;
            } else if ((adr & 0xc000) == 0x4000) {
                bool chunk3 = adr & 0x2000;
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

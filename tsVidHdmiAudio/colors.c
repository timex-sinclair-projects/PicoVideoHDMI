#include <string.h>
#include <Arduino.h>
#include <stdint.h>
#include <math.h>
#include "vidDefs.h"

// Line renderers for 640 x 240 in RGB565, two pixels a word (the first pixel in the low
// half). A line is 320 words. HSTX expands each pixel to TMDS.
//
// Colours start as 3-bit levels (2 bits for standard blue), as the 2068, ULAplus and
// PicoVideo define them, and become RGB565 in one place, px565(), with each level a
// fraction of full brightness (level / 7, or / 3).
//
// Each attribute byte's colours are worked out once, into two tables, whenever the
// palette changes:
//   attrPaper[f][a]  paper colour in both halves (f = flash phase: ink and paper swap)
//   attrDiff[a]      (ink ^ paper) in both halves
// and a pixel pair is paper ^ (diff & mask), where mask has 0xffff for each ink pixel.

extern unsigned char gDfRam[16384];
extern bool gUlaActive;
extern unsigned char gTsCol64Ink;
extern unsigned char gVidMode;
extern unsigned char gBorderColor;
extern unsigned char vgaFont[2048];
extern unsigned short gFlashCtr;
extern unsigned char gFlashMask;
extern unsigned char speccyBlack, biColor[4];

volatile bool gPaletteDirty = true;

// Standard colours: each channel off, at the normal level or full (BRIGHT). Index:
// bright << 3 | G R B, as the attribute. Bright black is black. The normal level is a
// setting, gNormal (register 55h): how bright a normal colour is, out of 255 for BRIGHT,
// before gamma.

// ULA Plus colours, 9 bits: GGGRRRBBB. The standard ULA Plus palette has only two blue
// bits (GGGRRRBB); writeUlaColor() extends the blue as before.
static uint16_t ulaDefault[64];   // the palette at start-up, for ulaPaletteReset()
static uint16_t __not_in_flash("tables") ulaColors[64] = {
    0x0000, 0x0008, 0x0010, 0x0018, 0x0020, 0x0029, 0x0031, 0x0039,
    0x0041, 0x0049, 0x0051, 0x0059, 0x0061, 0x0069, 0x0072, 0x007A,
    0x0082, 0x008A, 0x0092, 0x009A, 0x00A2, 0x00AA, 0x00B2, 0x00BB,
    0x00C3, 0x00CB, 0x00D3, 0x00DB, 0x00E3, 0x00EB, 0x00F3, 0x00FB,
    0x0104, 0x010C, 0x0114, 0x011C, 0x0124, 0x012C, 0x0134, 0x013C,
    0x0144, 0x014D, 0x0155, 0x015D, 0x0165, 0x016D, 0x0175, 0x017D,
    0x0185, 0x018D, 0x0196, 0x019E, 0x01A6, 0x01AE, 0x01B6, 0x01BE,
    0x01C6, 0x01CE, 0x01D6, 0x01DF, 0x01E7, 0x01EF, 0x01F7, 0x01FF};

void __not_in_flash_func(writeUlaColor)(uint16_t colorVal, uint8_t colorAdr) {
    if (colorAdr > 191)
        ulaColors[colorAdr & 63] = (colorVal << 1) | 0x0001;
    else
        ulaColors[colorAdr & 63] = (colorVal << 1);
    gPaletteDirty = true;
}

uint16_t __not_in_flash_func(readUlaColor)(uint8_t colorAdr) {
    if (colorAdr > 191)
        return ulaColors[colorAdr & 63];
    return ulaColors[colorAdr & 63] >> 1;
}

// Back to the start-up palette, as a ULAplus loses its palette at power-off.
// The same for PicoVideo's settings: the font, mode 3's colours and Speccy Black.
extern unsigned char vgaFont[2048];
static uint8_t fontDefault[2048], biColorDefault[4], speccyBlackDefault;

void ulaPaletteSave(void) {
    memcpy(ulaDefault, ulaColors, sizeof ulaColors);
    memcpy(fontDefault, vgaFont, sizeof fontDefault);
    memcpy(biColorDefault, biColor, sizeof biColorDefault);
    speccyBlackDefault = speccyBlack;
}

void ulaPaletteReset(void) {
    memcpy(ulaColors, ulaDefault, sizeof ulaColors);
    memcpy(vgaFont, fontDefault, sizeof fontDefault);
    memcpy(biColor, biColorDefault, sizeof biColorDefault);
    speccyBlack = speccyBlackDefault;
    gPaletteDirty = true;
}

// 8-bit levels to RGB565. The one place output colours are made.
static inline uint16_t px565(unsigned r8, unsigned g8, unsigned b8) {
    return (uint16_t)((r8 >> 3) << 11 | (g8 >> 2) << 5 | (b8 >> 3));
}

// Gamma: a level that is a fraction f of full brightness goes out as 255 * f^gamma.
// gGamma10 is gamma x 10 (register 54h): 10 is a straight line, more darkens the
// middle levels, less lightens them; the ends stay black and full. Core 1 writes it;
// vidGammaApply() (core 0, outside the line interrupt) turns it into these tables.
volatile uint8_t gGamma10 = GAMMA10_DEFAULT;
static uint8_t gammaApplied;
static uint8_t __not_in_flash("tables") level3[8], level2[4];   // 3- and 2-bit to 8-bit

volatile uint8_t gNormal = NORMAL_DEFAULT;
static uint8_t normalApplied, normal8;   // normal8: gNormal after gamma

static inline unsigned lv3(unsigned v) { return level3[v & 7]; }

// A standard colour, index bright << 3 | G R B.
static inline uint16_t stdColor(unsigned c) {
    unsigned on = (c & 8) ? 255u : normal8;
    return px565(c & 2 ? on : 0, c & 4 ? on : 0, c & 1 ? on : 0);
}
static inline unsigned lv2(unsigned v) { return level2[v & 3]; }

static unsigned gammaLevel(unsigned v, unsigned top, float g) {
    return (unsigned)(255.0f * powf((float)v / (float)top, g) + 0.5f);
}

// Returns whether the setting changed (so it can be saved). Out-of-range values are
// taken as the nearest end.
// The normal level (gNormal) goes through gamma too.
bool vidGammaApply(void) {
    unsigned g10 = gGamma10, n = gNormal;
    if (g10 < GAMMA10_MIN) g10 = GAMMA10_MIN;
    if (g10 > GAMMA10_MAX) g10 = GAMMA10_MAX;
    gGamma10 = (uint8_t)g10;
    if (g10 == gammaApplied && n == normalApplied && level3[7])
        return false;
    gammaApplied = (uint8_t)g10;
    normalApplied = (uint8_t)n;
    float g = g10 / 10.0f;
    for (unsigned v = 0; v < 8; v++) level3[v] = (uint8_t)gammaLevel(v, 7, g);
    for (unsigned v = 0; v < 4; v++) level2[v] = (uint8_t)gammaLevel(v, 3, g);
    normal8 = (uint8_t)gammaLevel(n, 255, g);
    gPaletteDirty = true;
    return true;
}

// RRRGGGBB (our standard colours) and GGGRRRBB (ULAplus, PicoVideo, mode 9) to RGB565.
static inline uint16_t rgb332To565(uint8_t c) {
    return px565(lv3(c >> 5), lv3((c >> 2) & 7), lv2(c & 3));
}

static inline uint16_t grb332To565(uint8_t c) {
    return px565(lv3((c >> 2) & 7), lv3(c >> 5), lv2(c & 3));
}

static uint32_t __not_in_flash("tables") attrPaper[2][256];
static uint32_t __not_in_flash("tables") attrDiff[256];
static const uint32_t *gPaper = attrPaper[0];   // this frame's flash phase
static uint32_t stdBorder[8];                   // the standard colours, both halves

// Ink-pixel masks for a pair of pixels: two bits, MSB first, first pixel in the low
// half. (The 32-column modes double each bit, so they use -(bit) for both pixels.)
static const uint32_t __not_in_flash("masks") mask2[4] = {
    0x00000000, 0xffff0000, 0x0000ffff, 0xffffffff,
};

// Mode 9's two pages, written by core 1, and the page shown this frame.
uint8_t gHi8[2][HI8_PAGE] __attribute__((aligned(4)));
extern volatile uint8_t gHi8Show;
static uint8_t hiShown;
static uint16_t __not_in_flash("tables") grb565[256];   // GGGRRRBB to RGB565

// Mode 3: two bits a pixel, each pixel doubled, so a pixel is one word.
static uint32_t __not_in_flash("tables") quadWord[4];

static void __not_in_flash_func(rebuildAttrTables)(bool ula) {
    for (unsigned a = 0; a < 256; a++) {
        uint16_t ink, paper;
        bool flash = false;
        if (ula) {
            unsigned clut = (a >> 6) << 4;   // CLUT 0..3, 16 entries each
            ink = grb332To565((uint8_t)(ulaColors[clut | (a & 7)] >> 1));
            paper = grb332To565((uint8_t)(ulaColors[clut | 8 | ((a >> 3) & 7)] >> 1));
        } else {
            unsigned bright = (a & 0x40) ? 8 : 0;
            ink = stdColor(bright | (a & 7));
            paper = stdColor(bright | ((a >> 3) & 7));
            // PicoVideo register 42h = 0: bright black is dark grey, not black.
            if (!speccyBlack && bright) {
                if ((a & 7) == 0) ink = rgb332To565(0x25);
                if ((a & 0x38) == 0) paper = rgb332To565(0x25);
            }
            flash = a & 0x80;
        }
        uint32_t p = paper * 0x00010001u, i = ink * 0x00010001u;
        attrPaper[0][a] = p;
        attrPaper[1][a] = flash ? i : p;     // inverting the bitmap = swapping the colours
        attrDiff[a] = p ^ i;
    }
    for (unsigned c = 0; c < 8; c++)
        stdBorder[c] = stdColor(c) * 0x00010001u;
    for (unsigned c = 0; c < 256; c++)
        grb565[c] = grb332To565((uint8_t)c);
    for (unsigned k = 0; k < 4; k++)
        quadWord[k] = grb332To565(biColor[k]) * 0x00010001u;
}

// Once a frame, before line 0.
void __not_in_flash_func(vidFrameStart)(void) {
    static bool lastUla = false;
    bool ula = gUlaActive;
    if (gPaletteDirty || ula != lastUla) {
        gPaletteDirty = false;
        lastUla = ula;
        rebuildAttrTables(ula);
    }
    gPaper = attrPaper[gFlashMask & 1];
    hiShown = gHi8Show & 1;   // a page change shows from a whole frame on: no tearing
}

// Mode 9 keeps the standard border colour: it needs 40h non-zero, which also turns the
// ULAplus palette on, and the border shouldn't change colour because of that.
static inline uint32_t borderWord(void) {
    if (gVidMode == VID_HIRES8)
        return stdBorder[(gBorderColor >> 3) & 7];
    return attrPaper[0][gBorderColor];
}

static inline __attribute__((always_inline)) uint32_t *fill(uint32_t *buf, uint32_t w, unsigned n) {
    for (unsigned i = 0; i < n; i++)
        buf[i] = w;
    return buf + n;
}

#define H_ACTIVE_WORDS 320  // 640 pixels, two a word
#define BORDER_WORDS 32     // 64 pixels either side of a 512-pixel picture

void __not_in_flash_func(vidDoTopBottBorder)(uint32_t *buf) {
    fill(buf, borderWord(), H_ACTIVE_WORDS);
}

// 32 columns: border, 32 cells of 16 pixels (each bitmap bit doubled), border.
static inline __attribute__((always_inline)) void vid32(const uint8_t *bm, const uint8_t *at,
                                                        unsigned atStep, uint32_t *buf) {
    const uint32_t *paperT = gPaper, *diffT = attrDiff;
    uint32_t border = borderWord();
    buf = fill(buf, border, BORDER_WORDS);
    for (unsigned i = 0; i < 32; i++) {
        unsigned a = at[i * atStep], b = bm[i];
        uint32_t p = paperT[a], d = diffT[a];
        buf[0] = p ^ (d & -(b >> 7));
        buf[1] = p ^ (d & -((b >> 6) & 1));
        buf[2] = p ^ (d & -((b >> 5) & 1));
        buf[3] = p ^ (d & -((b >> 4) & 1));
        buf[4] = p ^ (d & -((b >> 3) & 1));
        buf[5] = p ^ (d & -((b >> 2) & 1));
        buf[6] = p ^ (d & -((b >> 1) & 1));
        buf[7] = p ^ (d & -(b & 1));
        buf += 8;
    }
    fill(buf, border, BORDER_WORDS);
}

void __not_in_flash_func(vid32Df1)(uint16_t y_240, uint32_t *buf) {
    vid32(&gDfRam[makeTsBMapAdr(y_240)], &gDfRam[makeTsAttrAdr(y_240)], 1, buf);
}

void __not_in_flash_func(vid32Df2)(uint16_t y_240, uint32_t *buf) {
    vid32(&gDfRam[makeTsBMapAdr(y_240) + 8192], &gDfRam[makeTsAttrAdr(y_240) + 8192], 1, buf);
}

// Mode 2, hi-colour: DF1 bitmap, with an attribute byte for every bitmap byte at the
// same place in DF2 (8 x 1 attributes).
void __not_in_flash_func(vid32HiRes)(uint16_t y_240, uint32_t *buf) {
    unsigned bmapAdr = makeTsBMapAdr(y_240);
    vid32(&gDfRam[bmapAdr], &gDfRam[bmapAdr + 8192], 1, buf);
}

// Mode 3, quad colour (PicoVideo): DF1 and DF2 read in plain linear order, 32 bytes a
// line each, two bits a pixel. Each DF1 byte gives four pixels, then the DF2 byte at the
// same place four more; biColor[] (register 47h) holds the four colours.
void __not_in_flash_func(vidQuad)(uint16_t y_240, uint32_t *buf) {
    unsigned line = y_240 - LINE_OFFSET;
    const uint8_t *p1 = &gDfRam[line * 32], *p2 = p1 + 8192;
    const uint32_t *q = quadWord;
    uint32_t border = borderWord();
    buf = fill(buf, border, BORDER_WORDS);
    for (unsigned i = 0; i < 32; i++) {
        unsigned b = p1[i];
        buf[0] = q[b >> 6];
        buf[1] = q[(b >> 4) & 3];
        buf[2] = q[(b >> 2) & 3];
        buf[3] = q[b & 3];
        b = p2[i];
        buf[4] = q[b >> 6];
        buf[5] = q[(b >> 4) & 3];
        buf[6] = q[(b >> 2) & 3];
        buf[7] = q[b & 3];
        buf += 8;
    }
    fill(buf, border, BORDER_WORDS);
}

// Mode 9: 512 pixels a line straight from the page, a byte a pixel, border either side.
void __not_in_flash_func(vidHi8)(uint16_t y_240, uint32_t *buf) {
    const uint32_t *src = (const uint32_t *)&gHi8[hiShown][(y_240 - LINE_OFFSET) * 512u];
    const uint16_t *t = grb565;
    uint32_t border = borderWord();
    buf = fill(buf, border, BORDER_WORDS);
    for (unsigned i = 0; i < 128; i++) {
        uint32_t v = src[i];
        buf[0] = t[v & 0xff] | (uint32_t)t[(v >> 8) & 0xff] << 16;
        buf[1] = t[(v >> 16) & 0xff] | (uint32_t)t[v >> 24] << 16;
        buf += 2;
    }
    fill(buf, border, BORDER_WORDS);
}

// 64 columns: border, then DF1 and DF2 bytes alternately, 8 pixels each, border.
// attr: one attribute for the whole screen (vid64), or per cell from each file's
// attributes (vid64A).
static inline __attribute__((always_inline)) uint32_t *byte8(uint32_t *buf, unsigned b,
                                                             uint32_t p, uint32_t d) {
    buf[0] = p ^ (d & mask2[b >> 6]);
    buf[1] = p ^ (d & mask2[(b >> 4) & 3]);
    buf[2] = p ^ (d & mask2[(b >> 2) & 3]);
    buf[3] = p ^ (d & mask2[b & 3]);
    return buf + 4;
}

static inline __attribute__((always_inline)) void vid64common(uint16_t y_240, uint32_t *buf,
                                                              bool perCell) {
    const uint8_t *bm1 = &gDfRam[makeTsBMapAdr(y_240)], *bm2 = bm1 + 8192;
    const uint8_t *at1 = &gDfRam[makeTsAttrAdr(y_240)], *at2 = at1 + 8192;
    const uint32_t *paperT = gPaper, *diffT = attrDiff;
    uint32_t p = paperT[gTsCol64Ink], d = diffT[gTsCol64Ink];
    uint32_t border = borderWord();
    buf = fill(buf, border, BORDER_WORDS);
    for (unsigned i = 0; i < 32; i++) {
        if (perCell) { p = paperT[at1[i]]; d = diffT[at1[i]]; }
        buf = byte8(buf, bm1[i], p, d);
        if (perCell) { p = paperT[at2[i]]; d = diffT[at2[i]]; }
        buf = byte8(buf, bm2[i], p, d);
    }
    fill(buf, border, BORDER_WORDS);
}

void __not_in_flash_func(vid64)(uint16_t y_240, uint32_t *buf) {
    vid64common(y_240, buf, false);
}

void __not_in_flash_func(vid64A)(uint16_t y_240, uint32_t *buf) {
    vid64common(y_240, buf, true);
}

// 80 columns of text, no border: character codes from 0, attributes from TEXTATTR_OFFSET.
void __not_in_flash_func(vid80C)(uint16_t y_240, uint32_t *buf) {
    unsigned row = (y_240 - LINE_OFFSET) >> 3, scan = (y_240 - LINE_OFFSET) & 7;
    const uint8_t *ch = &gDfRam[row * 80], *at = ch + TEXTATTR_OFFSET;
    const uint8_t *font = &vgaFont[scan];
    const uint32_t *paperT = gPaper, *diffT = attrDiff;
    for (unsigned i = 0; i < 80; i++) {
        unsigned a = at[i];
        buf = byte8(buf, font[ch[i] << 3], paperT[a], diffT[a]);
    }
}

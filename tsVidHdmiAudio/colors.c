#include <Arduino.h>
#include <stdint.h>
#include "vidDefs.h"

extern unsigned char gDfRam[16384];
extern bool gUlaActive;
extern unsigned char gTsCol64Ink;
extern unsigned char gBorderColor;
extern unsigned char vgaFont[2048];
extern unsigned char gVidMode;
extern unsigned short gFlashCtr;
extern unsigned char gFlashMask;


uint32_t * __not_in_flash_func(vidDoLeftRightBorder)(uint32_t *buf);

#define COL32 true
#define COL64 false

// Cached solid border scanline (640 pixels = 2560 bytes in SRAM)
static uint32_t cached_border_line[640];
static uint32_t cached_border_rgb = 0xFFFFFFFF;

// gamm values for standard colors
// the format for these tables is 00'RR'GG'BB
// This matches the ordering used by the HDMI engine
//                          black          blue            red             magenta         green           cyan            yellow          white
static uint32_t __not_in_flash("tables") color16Gamma[] = {0x00'00'00'00L, 0x00'00'00'80L, 0x00'80'00'00L, 0x00'80'00'80L, 0x00'00'80'00L, 0x00'00'80'80L, 0x00'80'80'00L, 0x00'80'80'80L,    // regular
                                                           0x00'20'20'20L, 0x00'00'00'ffL, 0x00'ff'00'00L, 0x00'ff'00'ffL, 0x00'00'ff'00L, 0x00'00'ff'ffL, 0x00'ff'ff'00L, 0x00'ff'ff'ffL};   // bright
/*
 Gamma values for ULA Plus colors
 These are lookup tables for the ULA Plus colors. They map
 gamma-ish corrected intensity values for the three colors
 in the ULA look-up table
*/
static uint8_t __not_in_flash("tables") gamma8R[] = {0x00, 0x24, 0x49, 0x6d, 0x92, 0xb6, 0xdb, 0xff};
static uint8_t __not_in_flash("tables") gamma8G[] = {0x00, 0x24, 0x49, 0x6d, 0x92, 0xb6, 0xdb, 0xff};
static uint8_t __not_in_flash("tables") gamma8B[] = {0x00, 0x24, 0x49, 0x6d, 0x92, 0xb6, 0xdb, 0xff};

/*
 ULA Plus colors table
  This table maps an attribute value to a GGGRRRBBB intensity value.
  Note that the standard ULA Plus only uses two bits for for the blue
  channel. The Pico software is responsible for properly handling the
  expanded 9 bit value while remaining compatible with the original
  GGGRRRBB values.
*/
static uint16_t __not_in_flash("tables") ulaColors[] = {0x0000, 0x0008, 0x0010, 0x0018, 0x0020, 0x0029, 0x0031, 0x0039, 
                                                        0x0041, 0x0049, 0x0051, 0x0059, 0x0061, 0x0069, 0x0072, 0x007A, 
                                                        0x0082, 0x008A, 0x0092, 0x009A, 0x00A2, 0x00AA, 0x00B2, 0x00BB, 
                                                        0x00C3, 0x00CB, 0x00D3, 0x00DB, 0x00E3, 0x00EB, 0x00F3, 0x00FB, 
                                                        0x0104, 0x010C, 0x0114, 0x011C, 0x0124, 0x012C, 0x0134, 0x013C, 
                                                        0x0144, 0x014D, 0x0155, 0x015D, 0x0165, 0x016D, 0x0175, 0x017D, 
                                                        0x0185, 0x018D, 0x0196, 0x019E, 0x01A6, 0x01AE, 0x01B6, 0x01BE, 
                                                        0x01C6, 0x01CE, 0x01D6, 0x01DF, 0x01E7, 0x01EF, 0x01F7, 0x01FF};

void writeUlaColor(uint16_t colorVal, uint8_t colorAdr){

  if (colorAdr > 191){
    ulaColors[colorAdr & 63] = (colorVal << 1) | 0x0001;
  } else {
    ulaColors[colorAdr & 63] = (colorVal << 1);
  }
}

uint16_t readUlaColor(uint8_t colorAdr){
  if (colorAdr > 191){
    return ulaColors[colorAdr & 63];
  } else {
    return ulaColors[colorAdr & 63] >> 1;
  }
}

// Fast inline 8-pixel renderer for 64/80-column modes (no col32 branch, no call overhead)
static inline uint32_t * __not_in_flash_func(render8Pixels64)(uint8_t attrByte, uint8_t bitMap, bool ulaFlag, uint32_t *buf) {
    uint32_t lut[2];
    if (ulaFlag) {
        uint8_t fb = (attrByte >> 2) & 0x30;
        uint16_t cInk = ulaColors[fb | (attrByte & 0x07)];
        uint16_t cPap = ulaColors[((attrByte >> 3) & 0x07) | 8];
        lut[1] = gamma8B[cInk & 0x07] | (gamma8G[(cInk >> 6) & 0x07] << 8) | (gamma8R[(cInk >> 3) & 0x07] << 16);
        lut[0] = gamma8B[cPap & 0x07] | (gamma8G[(cPap >> 6) & 0x07] << 8) | (gamma8R[(cPap >> 3) & 0x07] << 16);
    } else {
        uint8_t fb = (attrByte & 0x40) ? 0x08 : 0x00;
        if ((gFlashMask & 0x01) && (attrByte & 0x80)) bitMap ^= 0xFF;
        lut[1] = color16Gamma[fb | (attrByte & 0x07)];
        lut[0] = color16Gamma[fb | ((attrByte >> 3) & 0x07)];
    }

    buf[0] = lut[(bitMap >> 7) & 1];
    buf[1] = lut[(bitMap >> 6) & 1];
    buf[2] = lut[(bitMap >> 5) & 1];
    buf[3] = lut[(bitMap >> 4) & 1];
    buf[4] = lut[(bitMap >> 3) & 1];
    buf[5] = lut[(bitMap >> 2) & 1];
    buf[6] = lut[(bitMap >> 1) & 1];
    buf[7] = lut[ bitMap       & 1];
    return buf + 8;
}

// Precomputed 4-pixel bit-expansion masks in SRAM (16 * 16 bytes = 256 bytes)
static uint32_t __not_in_flash("tables") nibble_mask[16][4] = {
    {0x00000000, 0x00000000, 0x00000000, 0x00000000},
    {0x00000000, 0x00000000, 0x00000000, 0xFFFFFFFF},
    {0x00000000, 0x00000000, 0xFFFFFFFF, 0x00000000},
    {0x00000000, 0x00000000, 0xFFFFFFFF, 0xFFFFFFFF},
    {0x00000000, 0xFFFFFFFF, 0x00000000, 0x00000000},
    {0x00000000, 0xFFFFFFFF, 0x00000000, 0xFFFFFFFF},
    {0x00000000, 0xFFFFFFFF, 0xFFFFFFFF, 0x00000000},
    {0x00000000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF},
    {0xFFFFFFFF, 0x00000000, 0x00000000, 0x00000000},
    {0xFFFFFFFF, 0x00000000, 0x00000000, 0xFFFFFFFF},
    {0xFFFFFFFF, 0x00000000, 0xFFFFFFFF, 0x00000000},
    {0xFFFFFFFF, 0x00000000, 0xFFFFFFFF, 0xFFFFFFFF},
    {0xFFFFFFFF, 0xFFFFFFFF, 0x00000000, 0x00000000},
    {0xFFFFFFFF, 0xFFFFFFFF, 0x00000000, 0xFFFFFFFF},
    {0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0x00000000},
    {0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF}
};

static inline uint32_t * __not_in_flash_func(render8Pixels64Ultra)(
    uint8_t attrByte, uint8_t bitMap, bool ulaFlag, uint32_t *buf)
{
    uint32_t bg, fg;
    if (!ulaFlag) {
        uint8_t fb = (attrByte & 0x40) ? 0x08 : 0x00;
        if ((gFlashMask & 0x01) && (attrByte & 0x80)) bitMap ^= 0xFF;
        fg = color16Gamma[fb | (attrByte & 0x07)];
        bg = color16Gamma[fb | ((attrByte >> 3) & 0x07)];
    } else {
        uint8_t fb = (attrByte >> 2) & 0x30;
        uint16_t cInk = ulaColors[fb | (attrByte & 0x07)];
        uint16_t cPap = ulaColors[((attrByte >> 3) & 0x07) | 8];
        fg = gamma8B[cInk & 0x07] | (gamma8G[(cInk >> 6) & 0x07] << 8) | (gamma8R[(cInk >> 3) & 0x07] << 16);
        bg = gamma8B[cPap & 0x07] | (gamma8G[(cPap >> 6) & 0x07] << 8) | (gamma8R[(cPap >> 3) & 0x07] << 16);
    }

    uint32_t diff = fg ^ bg;
    const uint32_t *mHi = nibble_mask[bitMap >> 4];
    const uint32_t *mLo = nibble_mask[bitMap & 0x0F];

    buf[0] = bg ^ (diff & mHi[0]);
    buf[1] = bg ^ (diff & mHi[1]);
    buf[2] = bg ^ (diff & mHi[2]);
    buf[3] = bg ^ (diff & mHi[3]);
    buf[4] = bg ^ (diff & mLo[0]);
    buf[5] = bg ^ (diff & mLo[1]);
    buf[6] = bg ^ (diff & mLo[2]);
    buf[7] = bg ^ (diff & mLo[3]);
    return buf + 8;
}

static inline uint32_t __not_in_flash_func(resolve_border_rgb)(uint8_t attrByte, bool ulaFlag) {
    if (ulaFlag) {
        uint8_t idx = ((attrByte >> 3) & 0x07) | 8;
        uint16_t c = ulaColors[idx];
        return gamma8B[c & 0x07] | (gamma8G[(c >> 6) & 0x07] << 8) | (gamma8R[(c >> 3) & 0x07] << 16);
    }
    uint8_t idx = ((attrByte & 0x40) ? 0x08 : 0x00) | ((attrByte >> 3) & 0x07);
    return color16Gamma[idx];
}

//
// Populate the video line buffer with on characters worth
//  of 24 bit color information
//
// Entry:
//  attrByte      TS attribute byte
//  bitMap        the bitmap for the character position
//  ulaFlag       true if using the ULA palette otherwise use standard colors
//  col32         true if this is a 32 column video mode. this is necessary
//                  because 32 column modes need to write a pixel twice
//  *buf          address of video line buffer
//
// Exit:
//  returns the current buffer address
//
uint32_t * __not_in_flash_func(getColor32)(uint8_t attrByte, uint8_t bitMap, bool ulaFlag, bool col32, uint32_t *buf) {
    uint32_t lut[2]; // lut[0] = paper, lut[1] = ink

    if (ulaFlag) {
        uint8_t fb = (attrByte >> 2) & 0x30;
        uint8_t inkIdx   = fb | (attrByte & 0x07);
        uint8_t paperIdx = ((attrByte >> 3) & 0x07) | 8;
        uint16_t cInk = ulaColors[inkIdx];
        uint16_t cPap = ulaColors[paperIdx];
        lut[1] = gamma8B[cInk & 0x07] | (gamma8G[(cInk >> 6) & 0x07] << 8) | (gamma8R[(cInk >> 3) & 0x07] << 16);
        lut[0] = gamma8B[cPap & 0x07] | (gamma8G[(cPap >> 6) & 0x07] << 8) | (gamma8R[(cPap >> 3) & 0x07] << 16);
    } else {
        uint8_t fb = (attrByte & 0x40) ? 0x08 : 0x00;
        if ((gFlashMask & 0x01) && (attrByte & 0x80)) bitMap ^= 0xFF;
        lut[1] = color16Gamma[fb | (attrByte & 0x07)];
        lut[0] = color16Gamma[fb | ((attrByte >> 3) & 0x07)];
    }

    // Branchless unrolled 8-pixel expansion
    if (col32) {
        uint32_t c;
        c = lut[(bitMap >> 7) & 1]; buf[0]  = c; buf[1]  = c;
        c = lut[(bitMap >> 6) & 1]; buf[2]  = c; buf[3]  = c;
        c = lut[(bitMap >> 5) & 1]; buf[4]  = c; buf[5]  = c;
        c = lut[(bitMap >> 4) & 1]; buf[6]  = c; buf[7]  = c;
        c = lut[(bitMap >> 3) & 1]; buf[8]  = c; buf[9]  = c;
        c = lut[(bitMap >> 2) & 1]; buf[10] = c; buf[11] = c;
        c = lut[(bitMap >> 1) & 1]; buf[12] = c; buf[13] = c;
        c = lut[ bitMap       & 1]; buf[14] = c; buf[15] = c;
        return buf + 16;
    } else {
        buf[0] = lut[(bitMap >> 7) & 1];
        buf[1] = lut[(bitMap >> 6) & 1];
        buf[2] = lut[(bitMap >> 5) & 1];
        buf[3] = lut[(bitMap >> 4) & 1];
        buf[4] = lut[(bitMap >> 3) & 1];
        buf[5] = lut[(bitMap >> 2) & 1];
        buf[6] = lut[(bitMap >> 1) & 1];
        buf[7] = lut[ bitMap       & 1];
        return buf + 8;
    }
}


void __not_in_flash_func(vid32Df1)(uint16_t y_240, uint32_t *buf){
uint16_t bmapAdr, attrAdr;
uint8_t i;

  bmapAdr = makeTsBMapAdr((y_240));
  attrAdr = makeTsAttrAdr((y_240));

  buf = vidDoLeftRightBorder(buf);
  for(i = 0; i < 32; i++){
    buf = getColor32(gDfRam[attrAdr++], gDfRam[bmapAdr++], gUlaActive, COL32, buf);
  }
  buf = vidDoLeftRightBorder(buf);

}

void __not_in_flash_func(vid32Df2)(uint16_t y_240, uint32_t *buf){
uint16_t bmapAdr, attrAdr;
uint8_t i;

  bmapAdr = makeTsBMapAdr((y_240)) + 8192;
  attrAdr = makeTsAttrAdr((y_240)) + 8192;

  buf = vidDoLeftRightBorder(buf);
  for(i = 0; i < 32; i++){
    buf = getColor32(gDfRam[attrAdr++], gDfRam[bmapAdr++], gUlaActive, COL32, buf);
  }
  buf = vidDoLeftRightBorder(buf);
}

void __not_in_flash_func(vid32HiRes)(uint16_t y_240, uint32_t *buf){
uint16_t bmapAdr, attrAdr;
uint8_t i;

  bmapAdr = makeTsBMapAdr((y_240));
  attrAdr = makeTsAttrAdr((y_240)) + 8192;

  buf = vidDoLeftRightBorder(buf);
  for(i = 0; i < 32; i++){
    buf = getColor32(gDfRam[attrAdr++], gDfRam[bmapAdr++], gUlaActive, COL32, buf);
  }
  buf = vidDoLeftRightBorder(buf);
}

void __not_in_flash_func(vid64)(uint16_t y_240, uint32_t *buf){
uint16_t bmapAdr, bmapAdrH;
uint8_t i;

  bmapAdr = makeTsBMapAdr((y_240));
  bmapAdrH = bmapAdr + 8192;

  buf = vidDoLeftRightBorder(buf);
  for(i = 0; i < 32; i++){
buf = render8Pixels64Ultra(gTsCol64Ink, gDfRam[bmapAdr++], gUlaActive, buf);
buf = render8Pixels64Ultra(gTsCol64Ink, gDfRam[bmapAdrH++], gUlaActive, buf);

    // buf = getColor32(gTsCol64Ink, gDfRam[bmapAdr++], gUlaActive, COL64, buf);
    // buf = getColor32(gTsCol64Ink, gDfRam[bmapAdrH++], gUlaActive, COL64, buf);
  }
  buf = vidDoLeftRightBorder(buf);
}

void __not_in_flash_func(vid64A)(uint16_t y_240, uint32_t *buf){
uint16_t bmapAdr, bmapAdrH;
uint16_t attrAdr, attrAdrH;
uint8_t i;

  bmapAdr   = makeTsBMapAdr((y_240));
  bmapAdrH  = bmapAdr + 8192;
  attrAdr   = makeTsAttrAdr((y_240));
  attrAdrH  = attrAdr + 8192;

  buf = vidDoLeftRightBorder(buf);
  for(i = 0; i < 32; i++){
buf = render8Pixels64Ultra(gDfRam[attrAdr++], gDfRam[bmapAdr++], gUlaActive, buf);
buf = render8Pixels64Ultra(gDfRam[attrAdrH++], gDfRam[bmapAdrH++], gUlaActive, buf);

    // buf = getColor32(gDfRam[attrAdr++], gDfRam[bmapAdr++], gUlaActive, COL64, buf);
    // buf = getColor32(gDfRam[attrAdrH++], gDfRam[bmapAdrH++], gUlaActive, COL64, buf);
  }
  buf = vidDoLeftRightBorder(buf);
}


void __not_in_flash_func(vid80C)(uint16_t y_240, uint32_t *buf){
uint16_t charAdr, attrAdr;
uint8_t i;
uint16_t charCode, scanLine;

  charAdr   = ((y_240 - LINE_OFFSET) >> 3) * 80;
  scanLine  = (y_240 - LINE_OFFSET) & 7;
  attrAdr   = charAdr + TEXTATTR_OFFSET;

  for(i = 0; i < 80; i++){
    charCode = (gDfRam[charAdr++] << 3) | scanLine;

buf = render8Pixels64Ultra(gDfRam[attrAdr++], vgaFont[charCode], gUlaActive, buf);

//    buf = getColor32(gDfRam[attrAdr++], vgaFont[charCode], gUlaActive, COL64, buf);
  }
}


uint32_t * __not_in_flash_func(vidDoLeftRightBorder)(uint32_t *buf) {
    uint32_t rgb = resolve_border_rgb(gBorderColor, gUlaActive);
    for (int i = 0; i < 64; i++) { // 4 cells * 16 doubled pixels = 64 pixels
        buf[i] = rgb;
    }
    return buf + 64;
}

void __not_in_flash_func(vidDoTopBottBorder)(uint32_t *buf) {
    uint32_t rgb = resolve_border_rgb(gBorderColor, gUlaActive);
    if (rgb != cached_border_rgb) {
        cached_border_rgb = rgb;
        for (int i = 0; i < 640; i++) cached_border_line[i] = rgb;
    }
    memcpy(buf, cached_border_line, 640 * sizeof(uint32_t)); // Fast burst copy!
}


#include <Arduino.h>
#include <stdint.h>

#define SOFTWARE_VER 0x46   // read from register 7Fh: the PicoVideo version this matches

#define ATTR_BLACK 0x00
#define ATTR_BLUE 0x01
#define ATTR_RED 0x02
#define ATTR_MAGENTA 0x03
#define ATTR_GREEN 0x04
#define ATTR_CYAN 0x05
#define ATTR_YELLOW 0x06
#define ATTR_WHITE 0x7
#define ATTR_BRIGHT 0x40
#define ATTR_FLASH 0x80


// ULA Plus register I/O addresses
#define ULA_ADR_REG 0xbf3b
#define ULA_DAT_REG 0xff3b

// 80 column text port I/O address
#define TEXT_PORT 0x20
#define TEST_PORT 0x21

#define HIRES_DAT   0xE0
#define HIRES_ADRL  0xE1
#define HIRES_ADRH  0xE2


// Offset for the display files in our local 16k memory
#define DF1_OFFSET 0
#define DF2_OFFSET 8192

// #define TEXTSCRN_SIZE 2048
// #define TEXTCHAR_OFFSET ((48 * 1024) - (2 * TEXTSCRN_SIZE))
// #define TEXTATTR_OFFSET ((48 * 1024) - TEXTSCRN_SIZE)

//#define TEXTATTR_OFFSET 1536
#define TEXTATTR_OFFSET 1920

#define LINE_OFFSET 24

#define makeTsBMapAdr(x) ((((x - LINE_OFFSET) & 0xC0) << 5) | (((x - LINE_OFFSET) & 0x38) << 2) | (((x - LINE_OFFSET) & 0x07) << 8))
#define makeTsAttrAdr(x) ((((x - LINE_OFFSET) & 0x00f8) << 2) + 0x1800)



// video mode mnemonics
// Note that all of these modes are valid in ULA Plus mode. In that case, they use the ULA Plus 
//  palette instead of the standard TS palette.
//
#define VID_32DF1   0x00        // standard TS 32 column video using DF1 (this is the default on boot)
#define VID_32DF2   0x01        // TS 32 column video using DF2
#define VID_HIRES   0x02        // TS hires
#define VID_QCOLOR  0x03        // new quad color mode

#define VID_80C     0x05        // 80 column text mode -w- individual attributes in DF1
#define VID_64      0x06        // standard TS 64 column mode using DF1 & DF2 and a fixed attribute
#define VID_64A     0x07        // new TS 64 column mode that uses the attributes
#define VID_HIRES8  0x09        // 512 x 192, a byte a pixel (GGGRRRBB), two pages (ours)
#define HI8_PAGE    (512 * 192) // bytes in a mode 9 page

// Gamma x 10, register 54h: the range and the value until one is saved.
#define GAMMA10_MIN     5
#define GAMMA10_MAX     30
#define GAMMA10_DEFAULT 13    // 1.3: normal colours at about 64% of BRIGHT (182 -> 164)

// Normal (not BRIGHT) colours' level out of 255, register 55h. 182 is 5/7, as PicoVideo's
// photo palette: about half the light of BRIGHT on a typical display. A Spectrum's
// own output is nearer 205 (80%); 146 (4/7) is what this card used before.
#define NORMAL_DEFAULT  182

#ifdef __cplusplus
extern "C"{
#endif

void __not_in_flash_func(vid32Df1)(uint16_t y_240, uint32_t *buf);
void __not_in_flash_func(vid32Df2)(uint16_t y_240, uint32_t *buf);
void __not_in_flash_func(vid32HiRes)(uint16_t y_240, uint32_t *buf);
void __not_in_flash_func(vid80C)(uint16_t y_240, uint32_t *buf);
void __not_in_flash_func(vid64)(uint16_t y_240, uint32_t *buf);
void __not_in_flash_func(vid64A)(uint16_t y_240, uint32_t *buf);
void __not_in_flash_func(vidQuad)(uint16_t y_240, uint32_t *buf);
void __not_in_flash_func(vidHi8)(uint16_t y_240, uint32_t *buf);
void __not_in_flash_func(vidDoTopBottBorder)(uint32_t *buf);
void __not_in_flash_func(vidFrameStart)(void);

#ifdef __cplusplus
}
#endif

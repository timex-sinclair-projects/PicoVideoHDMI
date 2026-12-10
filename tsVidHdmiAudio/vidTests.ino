#include <Arduino.h>
#include <stdint.h>
#include <string.h>

extern unsigned char gVidMode;
extern unsigned char gDfRam[16384];
extern unsigned char gBorderColor;
extern unsigned char gTsCol64Ink;
extern unsigned short gFlashCtr;
extern unsigned char gFlashMask;
extern bool gUlaActive;

extern volatile uint32_t gStatRenderMax, gStatFillMax, gStatBusy, gStatTotal;
extern volatile uint32_t gStatSlotLate, gStatRenderLate, gStatFrames;
extern volatile uint8_t gAudioSource, gAudioPack;


void do80ColMode(void){
uint16_t i, j, vidAdr;
unsigned char testStr1[] = "1234567890";

// set the video mode
    gVidMode = VID_80C;

// write the attributes
    vidAdr = TEXTATTR_OFFSET;
    for(i = 0; i < (80 * 24); i++){
        gDfRam[vidAdr++] = ATTR_BRIGHT | (ATTR_BLUE << 3) | ATTR_YELLOW;
    }

// write test characters
    vidAdr = 0;
    for(j = 0; j < 16; j++){
        for(i = 0; i < 8; i++){
            memcpy(&gDfRam[vidAdr], testStr1, 10);
            vidAdr += 10;
        }
    }

    gDfRam[TEXTATTR_OFFSET + 81] = ATTR_BRIGHT | (ATTR_GREEN << 3) | ATTR_WHITE;
}



void do32Col(uint8_t dfNr){
uint16_t attrAdr, bmapAdr;
uint16_t i;

    if (dfNr == 2){
    // set the video mode
        gVidMode = VID_32DF2;
    // set the attributes
        attrAdr = 0x3800;
        for (i = 0; i < (32 * 24); i++){
            gDfRam[attrAdr++] = ATTR_BRIGHT | (ATTR_RED << 3) | ATTR_WHITE;
        }
        bmapAdr = 0x2000;
        for (i = 0; i < 6144; i++) gDfRam[bmapAdr++] = 0;

        attrAdr = 0x3800;
    // set the attributes for the corners
        gDfRam[attrAdr] = ATTR_BRIGHT | (ATTR_BLACK << 3) | ATTR_CYAN;
        gDfRam[attrAdr + 0x001f] = ATTR_BRIGHT | (ATTR_YELLOW << 3) | ATTR_BLACK;
        gDfRam[attrAdr + 0x02E0] = ATTR_BRIGHT | (ATTR_BLACK << 3) | ATTR_MAGENTA;
        gDfRam[attrAdr + 0x02ff] = ATTR_BRIGHT | (ATTR_WHITE << 3) | ATTR_BLACK;
    // set a random attribute
        gDfRam[attrAdr + 0x0199] = ATTR_BRIGHT | (ATTR_BLUE << 3) | ATTR_WHITE;

        bmapAdr = 0x2000;

    } else {
    // set the video mode
        gVidMode = VID_32DF1;
        attrAdr = 0x1800;

    // set the paper color
        for (i = 0; i < (32 * 24); i++){
            gDfRam[attrAdr++] = ATTR_BRIGHT | (ATTR_GREEN << 3) | ATTR_WHITE;
        }
        bmapAdr = 0x0000;
        for (i = 0; i < 6144; i++) gDfRam[bmapAdr++] = 0;


        attrAdr = 0x1800;
    // set the attributes for the corners
        gDfRam[attrAdr] = ATTR_BRIGHT | (ATTR_MAGENTA << 3) | ATTR_WHITE;
        gDfRam[attrAdr + 0x001f] = ATTR_FLASH | ATTR_BRIGHT | (ATTR_YELLOW << 3) | ATTR_MAGENTA;
        gDfRam[attrAdr + 0x02E0] = ATTR_BRIGHT | (ATTR_BLACK << 3) | ATTR_WHITE;
        gDfRam[attrAdr + 0x02ff] = ATTR_BRIGHT | (ATTR_WHITE << 3) | ATTR_BLACK;
    // set a random attribute
        gDfRam[attrAdr + 0x0190] = ATTR_FLASH | ATTR_BRIGHT | (ATTR_BLACK << 3) | ATTR_WHITE;

        bmapAdr = 0x0000;
    }

    // write some data to the screen
    gDfRam[bmapAdr + 0x0000] = 0xff;
    gDfRam[bmapAdr + 0x0100] = 0x00;
    gDfRam[bmapAdr + 0x0200] = 0xff;
    gDfRam[bmapAdr + 0x0300] = 0x00;
    gDfRam[bmapAdr + 0x0400] = 0xff;
    gDfRam[bmapAdr + 0x0500] = 0x00;
    gDfRam[bmapAdr + 0x0600] = 0xff;
    gDfRam[bmapAdr + 0x0700] = 0x00;

    gDfRam[bmapAdr + 0x001f] = 0xAA;
    gDfRam[bmapAdr + 0x011f] = 0x55;
    gDfRam[bmapAdr + 0x021f] = 0xAA;
    gDfRam[bmapAdr + 0x031f] = 0x55;
    gDfRam[bmapAdr + 0x041f] = 0xAA;
    gDfRam[bmapAdr + 0x051f] = 0x55;
    gDfRam[bmapAdr + 0x061f] = 0xAA;
    gDfRam[bmapAdr + 0x071f] = 0x55;


    gDfRam[bmapAdr + 0x10E0] = 0xAA;
    gDfRam[bmapAdr + 0x11E0] = 0x55;
    gDfRam[bmapAdr + 0x12E0] = 0xAA;
    gDfRam[bmapAdr + 0x13E0] = 0x55;
    gDfRam[bmapAdr + 0x14E0] = 0xAA;
    gDfRam[bmapAdr + 0x15E0] = 0x55;
    gDfRam[bmapAdr + 0x16E0] = 0xAA;
    gDfRam[bmapAdr + 0x17E0] = 0x55;

    gDfRam[bmapAdr + 0x10ff] = 0xAA;
    gDfRam[bmapAdr + 0x11ff] = 0x55;
    gDfRam[bmapAdr + 0x12ff] = 0xAA;
    gDfRam[bmapAdr + 0x13ff] = 0x55;
    gDfRam[bmapAdr + 0x14ff] = 0xAA;
    gDfRam[bmapAdr + 0x15ff] = 0x55;
    gDfRam[bmapAdr + 0x16ff] = 0xAA;
    gDfRam[bmapAdr + 0x17ff] = 0x55;

}

void doCol64(void){

    gTsCol64Ink = (ATTR_BLACK << 3) | (~ATTR_BLACK & 7);
    do32Col(2);
    do32Col(1);
    gVidMode = VID_64;
}

void doCol64A(void){

    gTsCol64Ink = (ATTR_BLACK << 3) | (~ATTR_BLACK & 7);
    do32Col(2);
    do32Col(1);
    gVidMode = VID_64A;
}

// Non-blocking: loop() on core 0 calls this over and over; video runs in its interrupt. With the bus connected the
// 2068 owns the screen; the number keys draw Jeff's test patterns over it.
void testPoll(void){
static uint32_t last_print = 0;
static bool menuShown = false;
static uint32_t lastWrites = 0, lastScreen = 0, lastIo = 0, lastReads = 0;
extern volatile uint32_t gBusWrites, gBusScreenWrites, gBusIoWrites, gBusIoReads, gBusIoLog[32], gBusIoLogN, gBeepEvents, gAyWrites;
static uint32_t lastBeep = 0, lastAy = 0;

    if (!Serial) {
        menuShown = false;
        return;
    }
    if (!menuShown) {
        menuShown = true;
        Serial.println("1-5. Jeff's test screens: DF1, DF2, 64 col, 64 col + attrs, 80 col text");
        Serial.println("h. hi-colour test   t/f. ULAplus on/off");
        Serial.println("a. audio: silence, 1 kHz tone, push ring, 2068 beeper and AY   p. 1 or 4 samples a packet");
        Serial.println("v. HDMI always on, or following the 2068's power (the default)");
        Serial.println("b. last 32 I/O writes from the 2068   g. bus pin levels");
        Serial.println("[ ]. gamma down / up by 0.1   { }. normal colours' level down / up by 5 (both kept)");
    }

    if (millis() - last_print >= 1000) {
        last_print = millis();
        float mhz = clock_get_hz(clk_sys) / 1e6f;
        uint32_t r = gStatRenderMax, f = gStatFillMax;
        gStatRenderMax = 0; gStatFillMax = 0;
        uint32_t frames = gStatFrames; gStatFrames = 0;
        uint32_t total = gStatTotal ? gStatTotal : 1;
        uint32_t w = gBusWrites, sw = gBusScreenWrites, io = gBusIoWrites, rd = gBusIoReads;
        uint32_t be = gBeepEvents;
        uint32_t aw = gAyWrites;
        Serial.printf("2068 %s, HDMI %s, gamma %u.%u, normal %u%s | ", gHostOn ? "on" : "off",
                      gHostOn || gVideoAlwaysOn ? "on" : "off", gGamma10 / 10, gGamma10 % 10,
                      gNormal, settingsFound() ? "" : " (no EEPROM)");
        Serial.printf("audio %d, beeper changes/s %lu, AY writes/s %lu | ", gAudioSource, be - lastBeep, aw - lastAy);
        lastBeep = be;
        lastAy = aw;
        Serial.printf("mode %d ula %d border %d | bus writes/s %lu, screen %lu, io %lu, INs answered %lu | render worst %.2f us,"
                      " slot worst %.2f us, video %.1f%% of core 0 | %lu frames/s, late %lu/%lu\n",
                      gVidMode, gUlaActive, gBorderColor >> 3, w - lastWrites, sw - lastScreen, io - lastIo, rd - lastReads,
                      r / mhz, f / mhz, 100.0f * gStatBusy / total, frames, gStatSlotLate, gStatRenderLate);
        lastWrites = w; lastScreen = sw; lastIo = io; lastReads = rd;
    }

    if (Serial.available() == 0) return;
    char serIn = Serial.read();
    switch (serIn){
    case '1': do32Col(1); break;
    case '2': do32Col(2); break;
    case '3': doCol64(); break;
    case '4': doCol64A(); break;
    case '5': do80ColMode(); break;
    case 'h': case 'H': do32Col(1); gVidMode = VID_HIRES; break;
    case 't': case 'T': gUlaActive = true; break;
    case 'f': case 'F': gUlaActive = false; break;
    case 'a': case 'A': gAudioSource = (gAudioSource + 1) % 4; break;
    case 'p': case 'P': gAudioPack = gAudioPack == 1 ? 4 : 1; break;
    case '[':
        if (gGamma10 > GAMMA10_MIN) gGamma10--;
        Serial.printf("gamma %u.%u\n", gGamma10 / 10, gGamma10 % 10);
        break;
    case ']':
        if (gGamma10 < GAMMA10_MAX) gGamma10++;
        Serial.printf("gamma %u.%u\n", gGamma10 / 10, gGamma10 % 10);
        break;
    case '{':
        gNormal = gNormal > 5 ? gNormal - 5 : 0;
        Serial.printf("normal %u\n", gNormal);
        break;
    case '}':
        gNormal = gNormal < 250 ? gNormal + 5 : 255;
        Serial.printf("normal %u\n", gNormal);
        break;
    case 'v': case 'V':
        gVideoAlwaysOn = !gVideoAlwaysOn;
        Serial.println(gVideoAlwaysOn ? "HDMI always on" : "HDMI follows the 2068's power");
        break;
    case 'b': case 'B': {
        uint32_t n = gBusIoLogN, from = n > 32 ? n - 32 : 0;
        Serial.printf("%lu I/O writes since start; last %lu (port = data):\n", n, n - from);
        for (uint32_t i = from; i < n; i++) {
            uint32_t e = gBusIoLog[i % 32];
            Serial.printf("  OUT %04lX = %02lX\n", e >> 8, e & 0xff);
        }
        break;
    }
    case 'g': case 'G': {
        uint32_t lo = sio_hw->gpio_in, hi = sio_hw->gpio_hi_in;
        Serial.printf("D %02lX  A0-3 %lX  A15..A4 raw %03lX | MREQ %lu IORQ %lu RD %lu WR %lu RESET %lu M1 %lu RFSH %lu CLK %lu\n",
                      lo & 0xff, (lo >> 8) & 0xf, lo >> 20,
                      (hi >> 1) & 1, (hi >> 2) & 1, (hi >> 3) & 1, (hi >> 4) & 1,
                      (hi >> 5) & 1, (hi >> 6) & 1, (hi >> 7) & 1, (hi >> 8) & 1);
        break;
    }
    }
}

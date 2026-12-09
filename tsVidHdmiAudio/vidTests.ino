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

// extern volatile uint32_t max_render_us;
// extern volatile uint32_t last_render_us;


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

void testMain(void){
char serIn;
static uint32_t last_print = 0;

    while(!Serial){
        ;
    }

    gUlaActive = false;


// print the menu
    Serial.println("1. DF1 display");
    Serial.println("2. DF2 display");
    Serial.println("3. 64 column display");
    Serial.println("4. 64 column display with attributes");
    Serial.println("5. 80 column text display with attributes");


    while(1){
        // if (millis() - last_print >= 1000) {
        //     last_print = millis();
        //     uint32_t worst = max_render_us;
        //     max_render_us = 0; // Reset peak each second to see live changes when switching modes
        //     Serial.printf("Mode %d UlaEna %d | Worst line: %lu us (Last: %lu us)\n", gVidMode, gUlaActive, worst, last_render_us);
        // }

        if (Serial.available() != 0){
            serIn = Serial.read();

            switch (serIn){
            case '1':
            do32Col(1);
            break;
            case '2':
            do32Col(2);
            break;
            case '3':
                doCol64();
                break;
            case '4':
                doCol64A();
                break;
            case '5':
                do80ColMode();
                break;

            case 't':
            case 'T':
                gUlaActive = true;
                break;
            case 'f':
            case 'F':
                gUlaActive = false;
                break;
            }
        }
    }
}
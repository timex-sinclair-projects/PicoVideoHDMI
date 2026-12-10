#! zmakebas -a 10 -n pvhello
10 BORDER 1: PAPER 7: INK 0: CLS
20 PRINT AT 2,4;"PicoVideoHDMI test TAP"
30 PRINT AT 4,2;"Built on the Mac, loaded from"
40 PRINT AT 5,2;"the TS-Pico's SD card."
50 FOR n=0 TO 7: PRINT AT 8,4+n*3; PAPER n;"  ": NEXT n
60 FOR n=0 TO 12 STEP 4: BEEP .15,n: NEXT n
70 SOUND 7,62;8,15;0,200;1,0: PAUSE 25: SOUND 8,0
80 PRINT AT 12,2;"Beeper, then AY. Done."

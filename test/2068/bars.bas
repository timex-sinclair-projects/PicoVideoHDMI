#! zmakebas -a 10 -n bars
10 REM Colour bars: each colour normal, then BRIGHT, as on a Spectrum test card
20 BORDER 0: PAPER 0: INK 7: CLS
30 FOR y=0 TO 21: FOR c=0 TO 7
40 PRINT AT y,c*4; PAPER c; BRIGHT 0;"  "; PAPER c; BRIGHT 1;"  ";
50 NEXT c: NEXT y
60 OUT 48955,84: LET g=IN 65339: OUT 48955,85: LET n=IN 65339
70 PRINT AT 21,0; PAPER 0; INK 7;"gamma ";g/10;", normal ";n;"    "

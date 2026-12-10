#! zmakebas -a 10 -n pvread
10 REM PicoVideo read-back test: INs from BF3Bh, FF3Bh, 20h and 21h
20 LET p=0: LET f=0: LET r=48955: LET d=65339
30 PRINT "PicoVideo read-back test"
40 OUT r,127: LET g=IN d: LET w=70: LET n$="version 7Fh": GO SUB 900
50 OUT r,67: LET g=IN r: LET w=67: LET n$="register no.": GO SUB 900
60 OUT r,67: OUT d,0: LET g=IN d: LET w=0: LET n$="43h": GO SUB 900
70 OUT r,64: LET g=IN d: LET w=0: LET n$="40h": GO SUB 900
80 OUT r,63: OUT d,123: LET g=IN d: LET w=123: LET n$="palette 63": GO SUB 900
90 OUT 33,165: LET g=IN 33: LET w=165: LET n$="port 21h": GO SUB 900
100 REM font: letter A, index 41h*8 = 0208h
110 OUT r,68: OUT d,8: OUT r,69: OUT d,2: OUT r,70
120 LET k=0: RESTORE 130: PRINT "font A:";: FOR i=1 TO 8: READ w: LET g=IN d: PRINT " ";g;: IF g=w THEN LET k=k+1
125 NEXT i: PRINT: LET g=k: LET w=8: LET n$="font bytes right": GO SUB 900
130 DATA 60,102,102,126,102,102,102,0
140 REM screen copy: index 1800h, the first attribute
150 OUT r,68: OUT d,0: OUT r,69: OUT d,24: OUT r,72
160 LET g=IN d: LET w=PEEK 22528: LET n$="screen copy 48h": GO SUB 900
170 REM quad colours, as last set
180 OUT r,68: OUT d,0: OUT r,71
190 PRINT "quad colours: ";: FOR i=1 TO 4: PRINT IN d;" ";: NEXT i: PRINT
200 REM port 20h: sync bits, then bit 0 after a write
210 LET h=0: LET v=0: FOR i=1 TO 300: LET g=IN 32: IF g<128 THEN LET v=v+1
220 IF g-128*INT (g/128)<64 THEN LET h=h+1
230 NEXT i
240 PRINT "20h in 300 reads: VSync ";v;", HSync ";h
250 LET g=IN 32: PRINT "20h bit 0 before a write: ";g-2*INT (g/2)
260 OUT 32,0: LET g=IN 32: LET g=g-2*INT (g/2): LET w=1: LET n$="20h bit 0 after": GO SUB 900
270 PRINT p;" passed, ";f;" failed"
280 STOP
900 IF g=w THEN LET p=p+1: PRINT n$;": ";g;" ok": RETURN
910 LET f=f+1: PRINT n$;": ";g;" WANT ";w: RETURN

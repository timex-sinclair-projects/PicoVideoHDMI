; PicoVideo compatibility test for the TS2068 (and PicoVideoHDMI).
; Build: test/2068/build.sh. Loaded at 49152 by pvcompat.bas, which CLEARs 32767.
;
; Exercises PicoVideo's own features, which show only on PicoVideo or PicoVideoHDMI
; (the 2068's own display shows rubbish for most of it). A key moves to each next step:
;   1. Mode 3, quad colour (OUT 255,3), red border, colours set through registers 44h
;      and 47h: blue, red, green, white. Top half: bands 8 lines tall in that order.
;      Bottom half: fine stripes, blue red green white white green red blue, repeated.
;   2. Speccy Black off (register 42h = 0), black border: the left half of the screen
;      is BRIGHT black paper, so dark grey; the right half normal black.
;   3. Speccy Black back on (42h = 1): both halves black.
;   4. 64 columns (OUT 255,6) with register 43h: text for DF2's columns written
;      through DF1's addresses. Reads as whole words, upper case from DF1 and lower
;      case from DF2 alternating in the first line.
;   5. 80 columns (OUT 255,5): a line of the letter A.
;   6. The same, after loading a new A through registers 44h-46h: a box outline.
;   7. Mode 0, ULAplus palette turned on with 40h = 2 (PicoVideo takes any non-zero
;      value): paper and border red, ink black.
;   8. Back to BASIC, with the screens, mode, font and settings put back.
; Interrupts stay off throughout: BASIC and the system live in DF2's memory.

        DEVICE NOSLOT64K
        ORG 49152

SAVE    equ 8000h               ; 13824 bytes: DF1, then 6000h-7AFFh
CHARS   equ 23606
BORDCR  equ 23624
ULAREG  equ 0BF3Bh
ULADAT  equ 0FF3Bh

start:
        di
        ld (savedSP),sp
        ld sp,stackTop
        in a,(0FFh)             ; the mode now, if port FF reads back sensibly
        ld b,a
        and 0C0h
        jr nz,.mode0
        ld a,b
        and 7
        jr z,.keep
        cp 1
        jr z,.keep
        cp 2
        jr z,.keep
        cp 6
        jr z,.keep
.mode0: ld b,0
.keep:  ld a,b
        ld (savedFF),a
        ld hl,4000h
        ld de,SAVE
        ld bc,6912
        ldir
        ld hl,6000h
        ld bc,6912
        ldir

; ---- 1. Mode 3, quad colour
        ld a,44h                ; colour index 0
        ld e,0
        call ureg
        ld a,47h
        ld bc,ULAREG
        out (c),a
        ld b,ULADAT >> 8
        ld hl,quadCols
        ld d,4
.qc:    ld a,(hl)
        out (c),a
        inc hl
        dec d
        jr nz,.qc

        ld hl,4000h             ; DF1, linear, 32 bytes a line
        ld c,0                  ; line
.ql:    ld a,c
        cp 96
        jr nc,.stripes
        rrca                    ; bands: colour (line / 8) and 3, four pixels a byte
        rrca
        rrca
        and 3
        ld e,a
        add a,a
        add a,a
        add a,e                 ; * 5
        ld e,a
        add a,a
        add a,a
        add a,a
        add a,a                 ; * 80
        add a,e                 ; * 85 = 55h
        ld d,a
        ld e,a
        jr .qput
.stripes:
        ld d,1Bh                ; DF1: colours 0 1 2 3
        ld e,0E4h               ; DF2: colours 3 2 1 0
.qput:  ld b,32
.qb:    ld (hl),d
        set 5,h                 ; DF2 is 2000h above
        ld (hl),e
        res 5,h
        inc hl
        djnz .qb
        inc c
        ld a,c
        cp 192
        jr nz,.ql
        ld a,2
        out (0FEh),a
        ld a,3
        out (0FFh),a
        call waitkey

; ---- 2 and 3. Speccy Black
        xor a
        out (0FFh),a
        out (0FEh),a
        call clrBitmap
        ld hl,5800h             ; left half 47h (BRIGHT black paper), right half 07h
        ld c,24
.sr:    ld b,16
.sl:    ld (hl),47h
        inc hl
        djnz .sl
        ld b,16
.sr2:   ld (hl),07h
        inc hl
        djnz .sr2
        dec c
        jr nz,.sr
        ld hl,txtSb1
        ld bc,0200h
        call print
        ld hl,txtSb2
        ld bc,0400h
        call print
        ld hl,txtSb3
        ld bc,0600h
        call print
        ld a,42h
        ld e,0
        call ureg
        call waitkey
        ld a,42h
        ld e,1
        call ureg
        call waitkey

; ---- 4. 64 columns, DF2 through DF1's addresses
        ld a,7
        out (0FEh),a
        call clrBitmap          ; DF1
        ld a,43h
        ld e,1
        call ureg
        call clrBitmap          ; the card's DF2
        ld hl,m0b
        ld bc,0000h
        call print
        ld hl,m2b
        ld bc,0200h
        call print
        ld hl,m4b
        ld bc,0400h
        call print
        ld hl,m6b
        ld bc,0600h
        call print
        ld a,43h
        ld e,0
        call ureg
        ld hl,m0a
        ld bc,0000h
        call print
        ld hl,m2a
        ld bc,0200h
        call print
        ld hl,m4a
        ld bc,0400h
        call print
        ld hl,m6a
        ld bc,0600h
        call print
        ld a,6                  ; 64 columns, black ink on white
        out (0FFh),a
        call waitkey

; ---- 5 and 6. 80 columns and a new letter A
        ld hl,4000h             ; characters: spaces
        ld de,4001h
        ld bc,1919
        ld (hl),20h
        ldir
        ld hl,4000h + 1920      ; attributes: black on white
        ld de,4000h + 1921
        ld bc,1919
        ld (hl),38h
        ldir
        ld hl,t80a
        ld de,4000h
        call put80
        ld hl,t80b
        ld de,4000h + 2 * 80
        call put80
        ld hl,t80c
        ld de,4000h + 4 * 80
        call put80
        ld a,5
        out (0FFh),a
        call waitkey
        ld hl,boxA
        call loadA
        call waitkey
        ld hl,fontA             ; put the font's A back
        call loadA

; ---- 7. ULAplus palette on with 40h = 2
        xor a
        out (0FFh),a
        call clrBitmap
        ld hl,5800h
        ld de,5801h
        ld bc,767
        ld (hl),38h             ; ink 0, paper 7: palette entries 0 and 15
        ldir
        ld hl,txtU1
        ld bc,0200h
        call print
        ld hl,txtU2
        ld bc,0400h
        call print
        ld hl,txtU3
        ld bc,0600h
        call print
        ld a,0                  ; entry 0, CLUT 0 ink 0: black
        ld e,0
        call ureg
        ld a,15                 ; entry 15, CLUT 0 paper 7 (and border 7): red
        ld e,1Ch
        call ureg
        ld a,7
        out (0FEh),a
        ld a,40h
        ld e,2
        call ureg
        call waitkey

; ---- 8. Back as it was
        ld a,40h
        ld e,0
        call ureg
        ld a,42h
        ld e,1
        call ureg
        ld a,43h
        ld e,0
        call ureg
        ld a,(savedFF)
        out (0FFh),a
        ld hl,SAVE
        ld de,4000h
        ld bc,6912
        ldir
        ld de,6000h
        ld bc,6912
        ldir
        ld a,(BORDCR)
        rrca
        rrca
        rrca
        and 7
        out (0FEh),a
        ld sp,(savedSP)
        ei
        ret

; Write E to ULAplus/PicoVideo register A.
ureg:   ld bc,ULAREG
        out (c),a
        ld b,ULADAT >> 8
        out (c),e
        ret

; Load the 8 bytes at HL as character 41h (A) of the 80-column font.
loadA:  push hl
        ld a,44h                ; index 41h * 8 = 0208h
        ld e,08h
        call ureg
        ld a,45h
        ld e,02h
        call ureg
        ld a,46h
        ld bc,ULAREG
        out (c),a
        ld b,ULADAT >> 8
        pop hl
        ld d,8
.l:     ld a,(hl)
        out (c),a
        inc hl
        dec d
        jr nz,.l
        ret

; Clear the DF1 bitmap (4000h-57FFh).
clrBitmap:
        ld hl,4000h
        ld de,4001h
        ld bc,6143
        ld (hl),0
        ldir
        ret

; Copy the zero-terminated string at HL to DE (80 columns: character codes).
put80:  ld a,(hl)
        or a
        ret z
        ld (de),a
        inc hl
        inc de
        jr put80

; Print a zero-terminated string from HL at row B, column C, in DF1's bitmap.
print:  ld a,(hl)
        or a
        ret z
        push hl
        push bc
        ld l,a
        ld h,0
        add hl,hl
        add hl,hl
        add hl,hl
        ld de,(CHARS)
        add hl,de
        ex de,hl
        ld a,b
        and 18h
        or 40h
        ld h,a
        ld a,b
        and 7
        rrca
        rrca
        rrca
        or c
        ld l,a
        ld b,8
.ln:    ld a,(de)
        ld (hl),a
        inc de
        inc h
        djnz .ln
        pop bc
        inc c
        pop hl
        inc hl
        jr print

waitkey:
.up1:   call keys
        jr nz,.up1
.down:  call keys
        jr z,.down
.up2:   call keys
        jr nz,.up2
        ld bc,0
.wait:  dec bc
        ld a,b
        or c
        jr nz,.wait
        ret

keys:   xor a
        in a,(0FEh)
        cpl
        and 1Fh
        ret

savedSP: dw 0
savedFF: db 0

quadCols: db 03h, 1Ch, 0E0h, 0FFh       ; GGGRRRBB: blue, red, green, white
boxA:   db 0FFh, 81h, 81h, 81h, 81h, 81h, 81h, 0FFh
fontA:  db 3Ch, 66h, 66h, 7Eh, 66h, 66h, 66h, 00h

txtSb1: db "SPECCY BLACK OFF (42h=0):",0
txtSb2: db "LEFT GREY, RIGHT BLACK",0
txtSb3: db "KEY: 42h=1, BOTH BLACK, KEY",0
txtU1:  db "ULAPLUS ON WITH 40h=2:",0
txtU2:  db "PAPER AND BORDER RED",0
txtU3:  db "PRESS A KEY TO RETURN",0
t80a:   db "80 COLUMNS (MODE 5), 24 ROWS, THE VGA FONT",0
t80b:   db "AAAAAAAAAAAAAAAAAAAA  <- THE LETTER A; A KEY LOADS A BOX IN ITS PLACE (44h-46h)",0
t80c:   db "THEN A KEY FOR THE ULAPLUS STEP",0
m0a: db "ABCDEFGHIJKLMNOPQRSTUVWXYZ02468",0
m0b: db "abcdefghijklmnopqrstuvwxyz13579",0
m2a: db "6 OUN:D2WITNTRUHD1 DRSE 4h1",0
m2b: db "4CLMS F RTE HOG FSADESS(3=)",0
m4a: db "UPRCS RMD1 OE AEFO F",0
m4b: db "PE AEFO F,LWRCS RMD2",0
m6a: db "PESAKYFR8 OUN",0
m6b: db "RS  E O 0CLMS",0

        ds 64
stackTop:

        SAVEBIN "pvcompat.bin", start, $ - start

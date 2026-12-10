; DF2 and hi-colour test for the TS2068 (and PicoVideoHDMI).
; Build: test/2068/build.sh. Loaded at 49152 by df2hicol.bas, which CLEARs 32767.
;
; The 2068 keeps system code and BASIC in 6000h-7AFFh, the memory DF2 and the
; hi-colour attributes use, so this runs with interrupts off and puts both screen
; areas back before it returns:
;   1. DF2 (OUT 255,1): red border, a colour checkerboard and text, drawn at 6000h.
;      The BASIC screen, still in DF1, must not show.
;   2. Hi-colour (OUT 255,2): green border. The DF1 bitmap with an attribute for
;      every bitmap byte, at the same place in DF2. Each pixel line of a cell gets
;      its own paper and ink, which the normal mode can't do:
;        - columns 0-15: bitmap 00h, so each line shows its paper: a rainbow of
;          one-pixel stripes, black at the top of each cell, white at the bottom;
;        - columns 16-31: bitmap F0h, ink on the left half of each cell, paper on
;          the right, with ink the opposite colour of paper;
;        - columns 8-15 and 24-31 bright.
;   3. Back to the mode it found, with both screens restored.
; A key moves to the next step.

        DEVICE NOSLOT64K
        ORG 49152

SAVE    equ 8000h               ; 13824 bytes: DF1, then 6000h-7AFFh
CHARS   equ 23606               ; system variable: character set - 256
BORDCR  equ 23624               ; system variable: border colour in bits 3-5

start:
        di
        ld (savedSP),sp         ; the 2068's stack can sit in 6000h-7AFFh: use our own
        ld sp,stackTop
        ; The mode in use now, if port FF reads back sensibly; mode 0 if not.
        in a,(0FFh)
        ld b,a
        and 0C0h                ; interrupt-disable or EXROM bits: don't trust it
        jr nz,.mode0
        ld a,b
        and 7
        jr z,.keep              ; 0: DF1
        cp 1
        jr z,.keep              ; DF2
        cp 2
        jr z,.keep              ; hi-colour
        cp 6
        jr z,.keep              ; 64 columns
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

; ---- 1. DF2
        ld hl,6000h             ; bitmap clear
        ld de,6001h
        ld bc,6143
        ld (hl),0
        ldir
        ld hl,7800h             ; attributes: checkerboard, text rows white
        ld c,0                  ; row
.row:   ld b,0                  ; column
.col:   ld a,c
        cp 1
        jr z,.white
        cp 3
        jr z,.white
        cp 22
        jr z,.white
        ld a,c
        add a,b
        and 7
        ld d,a
        rlca
        rlca
        rlca
        ld e,a                  ; paper
        ld a,d
        cp 4
        ld a,7
        jr c,.ink
        xor a
.ink:   or e
        jr .put
.white: ld a,38h
.put:   ld (hl),a
        inc hl
        inc b
        ld a,b
        cp 32
        jr nz,.col
        inc c
        ld a,c
        cp 24
        jr nz,.row

        ld a,60h
        ld (scrHi),a
        ld hl,txtDf2a
        ld bc,0100h             ; row 1, column 0
        call print
        ld hl,txtDf2b
        ld bc,0300h
        call print
        ld hl,txtDf2c
        ld bc,1600h
        call print

        ld a,2                  ; red border
        out (0FEh),a
        ld a,1                  ; DF2
        out (0FFh),a
        call waitkey

; ---- 2. Hi-colour
        ld c,0                  ; pixel line y
.yl:    ld a,c                  ; HL = bitmap address of line y, column 0
        and 0C0h
        rrca
        rrca
        rrca
        ld h,a
        ld a,c
        and 7
        or h
        or 40h
        ld h,a
        ld a,c
        and 38h
        rlca
        rlca
        ld l,a
        ld a,c                  ; text rows 0 and 23: blank, white paper
        cp 8
        jr c,.txt
        cp 184
        jr nc,.txt
        and 7
        ld d,a
        rlca
        rlca
        rlca
        ld e,a                  ; paper = y and 7
        ld a,7
        sub d
        or e
        ld e,a                  ; ink = 7 - paper
        ld d,0
        jr .go
.txt:   ld e,38h
        ld d,1
.go:    ld b,0                  ; byte column x
.xl:    ld a,d
        or a
        ld a,0
        jr nz,.bm
        ld a,b
        cp 16
        ld a,0
        jr c,.bm
        ld a,0F0h
.bm:    ld (hl),a
        ld a,e
        bit 3,b
        jr z,.nb
        or 40h                  ; bright
.nb:    set 5,h                 ; the attribute sits 2000h above its bitmap byte
        ld (hl),a
        res 5,h
        inc l
        inc b
        ld a,b
        cp 32
        jr nz,.xl
        inc c
        ld a,c
        cp 192
        jr nz,.yl

        ld a,40h
        ld (scrHi),a
        ld hl,txtHi1
        ld bc,0000h
        call print
        ld hl,txtHi2
        ld bc,1700h
        call print

        ld a,4                  ; green border
        out (0FEh),a
        ld a,2                  ; hi-colour
        out (0FFh),a
        call waitkey

; ---- 3. Back as it was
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

; Print a zero-terminated string from HL at row B, column C, in the bitmap whose
; high byte is in scrHi (40h DF1, 60h DF2). Bitmap only; attributes are set apart.
print:  ld a,(hl)
        or a
        ret z
        push hl
        push bc
        ld l,a                  ; DE = the character's 8 bytes
        ld h,0
        add hl,hl
        add hl,hl
        add hl,hl
        ld de,(CHARS)
        add hl,de
        ex de,hl
        ld a,b                  ; HL = screen address of the cell's top line
        and 18h
        ld h,a
        ld a,(scrHi)
        or h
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

; Wait for every key up, then a key down, then up again.
waitkey:
.up1:   call keys
        jr nz,.up1
.down:  call keys
        jr z,.down
.up2:   call keys
        jr nz,.up2
        ld bc,0                 ; a little settling time
.wait:  dec bc
        ld a,b
        or c
        jr nz,.wait
        ret

; NZ if any key is down (all eight half-rows at once).
keys:   xor a
        in a,(0FEh)
        cpl
        and 1Fh
        ret

savedSP: dw 0
savedFF: db 0
scrHi:  db 40h

txtDf2a: db "DF2: THE SECOND SCREEN AT 6000h",0
txtDf2b: db "RED BORDER, COLOUR CHECKERBOARD",0
txtDf2c: db "PRESS A KEY FOR HI-COLOUR",0
txtHi1:  db "HI-COLOUR: A COLOUR PER LINE",0
txtHi2:  db "PRESS A KEY TO RETURN TO BASIC",0

        ds 64
stackTop:

        SAVEBIN "df2hicol.bin", start, $ - start

; PicoVideoHDMI demo: every screen mode, one after another, for the TS2068.
; Build: test/2068/build.sh. Loaded at 49152 by demo.bas, which CLEARs 32767.
;
; Watch the HDMI screen: the 2068's own display can't show most of these. A key moves
; on; screens that animate do so until the key:
;   1. Mode 0: 32 columns, the 8 colours normal, BRIGHT and FLASHing.
;   2. Mode 1: DF2, the second screen at 6000h, a colour checkerboard.
;   3. Mode 2: hi-colour, a paper and ink for every line of every cell.
;   4. Mode 6: 64 columns, one ink for the screen (port FFh bits 3-5), stepping through
;      the eight.
;   5. Mode 7: 64 columns with a colour for every cell, from DF1's and DF2's attributes.
;   6. Mode 3: quad colour, two bits a pixel, the four colours cycling.
;   7. Mode 5: 80 columns by 24, a colour for every character.
;   8. ULAplus: all 64 palette entries, papers on the left, inks on the right, one CLUT
;      to a band.
;   9. Mode 9: 512 x 192 in 256 colours, two pages swapping every half second.
; Then back to BASIC with the screens, mode and registers put back.
; Interrupts stay off throughout: BASIC and the system live in DF2's memory.

        DEVICE NOSLOT64K
        ORG 49152

SAVE    equ 8000h               ; 13824 bytes: DF1, then 6000h-7AFFh
CHARS   equ 23606               ; system variable: character set - 256
BORDCR  equ 23624               ; system variable: border colour in bits 3-5
ULAREG  equ 0BF3Bh
ULADAT  equ 0FF3Bh
TITLE   equ 4Fh                 ; bright white on blue
PLAIN   equ 07h                 ; white on black

start:
        di
        ld (savedSP),sp         ; the 2068's stack can sit in 6000h-7AFFh: use our own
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

; ---- 1. Mode 0
        xor a
        out (0FFh),a
        ld a,1
        out (0FEh),a
        call clrDF1
        ld hl,5800h
        ld bc,768
        ld a,PLAIN
        call fill
        ld hl,5800h
        ld a,0
        ld b,1
        ld de,tblTitle
        call setRows
        ld hl,5800h
        ld a,3
        ld b,3
        ld de,tblNormal
        call setRows
        ld hl,5800h
        ld a,8
        ld b,3
        ld de,tblBright
        call setRows
        ld hl,5800h
        ld a,13
        ld b,3
        ld de,tblFlash
        call setRows
        ld hl,5800h
        ld a,23
        ld b,1
        ld de,tblTitle
        call setRows
        ld a,40h
        ld (scrHi),a
        ld hl,t1a
        ld bc,0000h
        call print
        ld hl,t1b
        ld bc,0200h
        call print
        ld hl,t1c
        ld bc,0700h
        call print
        ld hl,t1d
        ld bc,0C00h
        call print
        ld hl,t1e
        ld bc,0E00h
        call print
        ld hl,t1f
        ld bc,1300h
        call print
        ld hl,tNext
        ld bc,1700h
        call print
        call waitkey

; ---- 2. Mode 1, DF2
        call clrDF2
        ld hl,7800h             ; checkerboard, rows 0, 2 and 23 for text
        ld c,0
.cr:    ld b,0
.cc:    ld a,c
        or a
        jr z,.ctitle
        cp 23
        jr z,.ctitle
        cp 2
        jr z,.cplain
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
        jr c,.cink
        xor a
.cink:  or e
        jr .cput
.ctitle:
        ld a,TITLE
        jr .cput
.cplain:
        ld a,PLAIN
.cput:  ld (hl),a
        inc hl
        inc b
        ld a,b
        cp 32
        jr nz,.cc
        inc c
        ld a,c
        cp 24
        jr nz,.cr
        ld a,60h
        ld (scrHi),a
        ld hl,t2a
        ld bc,0000h
        call print
        ld hl,t2b
        ld bc,0200h
        call print
        ld hl,tNext
        ld bc,1700h
        call print
        ld a,2
        out (0FEh),a
        ld a,1
        out (0FFh),a
        call waitkey

; ---- 3. Mode 2, hi-colour
        ld c,0                  ; pixel line y
.yl:    ld a,c                  ; HL = DF1 bitmap address of line y, column 0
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
        ld a,c
        cp 8
        jr c,.htxt
        cp 184
        jr nc,.htxt
        and 7                   ; paper = y and 7, ink its opposite
        ld d,a
        rlca
        rlca
        rlca
        ld e,a
        ld a,7
        sub d
        or e
        ld e,a
        ld d,0
        jr .hgo
.htxt:  ld e,TITLE
        ld d,1
.hgo:   ld b,0                  ; byte column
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
        or 40h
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
        ld hl,t3a
        ld bc,0000h
        call print
        ld hl,tNext
        ld bc,1700h
        call print
        ld a,4
        out (0FEh),a
        ld a,2
        out (0FFh),a
        call waitkey

; ---- 4. Mode 6, 64 columns, one ink
        xor a
        out (0FFh),a
        out (0FEh),a
        call clrDF1
        call clrDF2
        ld hl,lines64
        ld b,0
.l64:   ld a,(hl)
        cp 0FFh
        jr z,.l64e
        ld b,a                  ; row, then the text
        inc hl
        ld c,0
        call print64
        inc hl
        jr .l64
.l64e:  ld d,0                  ; ink
.ink:   ld a,d
        rlca
        rlca
        rlca
        or 6
        out (0FFh),a
        ld b,30
        call frames
        jr nz,.inkx
        ld a,d
        inc a
        and 7
        ld d,a
        jr .ink
.inkx:  call release

; ---- 5. Mode 7, 64 columns, colour per cell (same text)
        ld hl,5800h
        ld c,0                  ; row
.ar:    ld b,0                  ; column of each file
.ac:    ld a,c
        or a
        jr z,.atitle
        cp 23
        jr z,.atitle
        ld a,b                  ; paper = (column / 2 + row) and 7: four 64-column cells
        srl a
        add a,c
        and 7
        ld d,a
        rlca
        rlca
        rlca
        ld e,a
        ld a,d
        cp 4
        ld a,7
        jr c,.aink
        xor a
.aink:  or e
        jr .aput
.atitle:
        ld a,TITLE
.aput:  ld (hl),a               ; DF1's attribute
        set 5,h
        ld (hl),a               ; DF2's
        res 5,h
        inc hl
        inc b
        ld a,b
        cp 32
        jr nz,.ac
        inc c
        ld a,c
        cp 24
        jr nz,.ar
        ld hl,t5a
        ld bc,0000h
        call print64
        ld a,7
        out (0FFh),a
        call waitkey

; ---- 6. Mode 3, quad colour
        call quadLoad
        ld hl,4000h             ; DF1 then DF2, linear, 32 bytes a line each
        ld c,0
.ql:    ld a,c
        cp 96
        jr nc,.qs
        rrca                    ; top half: bands 8 lines tall, colour (line / 8) and 3
        rrca
        rrca
        and 3
        ld e,a
        add a,a
        add a,a
        add a,e
        ld e,a
        add a,a
        add a,a
        add a,a
        add a,a
        add a,e                 ; * 85: the colour in all four pixels
        ld d,a
        ld e,a
        jr .qp
.qs:    ld d,1Bh                ; bottom half: fine stripes, 0 1 2 3 then 3 2 1 0
        ld e,0E4h
.qp:    ld b,32
.qb:    ld (hl),d
        set 5,h
        ld (hl),e
        res 5,h
        inc hl
        djnz .qb
        inc c
        ld a,c
        cp 192
        jr nz,.ql
        ld hl,t6a
        ld bc,0000h
        call printQ
        ld hl,t6b
        ld bc,0B800h            ; line 184
        call printQ
        ld a,3
        out (0FFh),a
.qcyc:  ld b,25
        call frames
        jr nz,.qx
        ld hl,quadCols          ; rotate the four colours
        ld a,(hl)
        inc hl
        ld de,quadCols
        ld bc,3
        ldir
        ld (de),a
        call quadLoad
        jr .qcyc
.qx:    call release

; ---- 7. Mode 5, 80 columns
        ld hl,4000h             ; characters: spaces; attributes: white on black
        ld bc,1920
        ld a,20h
        call fill
        ld hl,4000h + 1920
        ld bc,1920
        ld a,PLAIN
        call fill
        ld hl,4000h + 1920      ; title row
        ld bc,80
        ld a,TITLE
        call fill
        ld hl,t7a
        ld de,4000h
        call put80
        ld de,4000h + 160       ; rows 2-21: every character, a colour to a row
        ld c,2
        ld a,20h
.r80:   push af
        ld a,c                  ; attribute: paper (row and 7), ink opposite, BRIGHT on
        and 7                   ; rows 10 and up
        ld b,a
        rlca
        rlca
        rlca
        ld l,a
        ld a,7
        sub b
        or l
        ld l,a
        ld a,c
        cp 10
        ld a,l
        jr c,.nb80
        or 40h
.nb80:  ld (attr80),a
        pop af
        ld b,80
.c80:   ld (de),a
        push af
        ld a,(attr80)
        push hl                 ; its attribute, 1920 bytes on
        ld hl,1920
        add hl,de
        ld (hl),a
        pop hl
        pop af
        inc de
        inc a
        cp 7Fh
        jr c,.c80n
        ld a,20h
.c80n:  djnz .c80
        inc c
        ld b,a
        ld a,c
        cp 22
        ld a,b
        jr nz,.r80
        ld hl,t7b
        ld de,4000h + 23 * 80
        call put80
        ld a,5
        out (0FFh),a
        call waitkey

; ---- 8. ULAplus, all 64 colours
        xor a
        out (0FFh),a
        call clrDF1
        ld hl,5800h             ; rows 0 and 21-23: CLUT 0 ink 0 on paper 0 (white, black)
        ld bc,768
        xor a
        call fill
        ld hl,5800h + 32        ; rows 1-20: four bands of five, one CLUT each
        ld c,0                  ; band row 0-19
.ur:    ld a,c                  ; CLUT = row / 5
        ld b,0
.u5:    sub 5
        jr c,.u5e
        inc b
        jr .u5
.u5e:   ld a,b
        rrca
        rrca
        ld e,a                  ; CLUT in bits 6-7
        ld b,0
.uc:    ld a,b
        cp 16
        jr nc,.uink
        srl a                   ; columns 0-15: paper (column / 2)
        rlca
        rlca
        rlca
        jr .uput
.uink:  sub 16                  ; columns 16-31: ink ((column - 16) / 2), bitmap set
        srl a
.uput:  or e
        ld (hl),a
        inc hl
        inc b
        ld a,b
        cp 32
        jr nz,.uc
        inc c
        ld a,c
        cp 20
        jr nz,.ur
        ld b,1                  ; set the bitmap of columns 16-31, rows 1-20
.ubr:   ld d,0                  ; pixel line in the cell
.ubl:   ld a,b                  ; HL = row B, line D, column 16
        and 18h
        or d
        or 40h
        ld h,a
        ld a,b
        and 7
        rrca
        rrca
        rrca
        or 16
        ld l,a
        ld a,0FFh
        ld e,16
.ubc:   ld (hl),a
        inc l
        dec e
        jr nz,.ubc
        inc d
        ld a,d
        cp 8
        jr nz,.ubl
        inc b
        ld a,b
        cp 21
        jr nz,.ubr
        ld a,40h
        ld (scrHi),a
        ld hl,t8a
        ld bc,0000h
        call print
        ld hl,t8b
        ld bc,1600h
        call print
        ld hl,tNext
        ld bc,1700h
        call print
        ld hl,palette           ; the 64 entries
        ld d,0
.up:    ld a,d
        ld e,(hl)
        push hl
        call ureg
        pop hl
        inc hl
        inc d
        ld a,d
        cp 64
        jr nz,.up
        ld a,40h                ; palette on
        ld e,1
        call ureg
        call waitkey
        ld a,40h
        ld e,0
        call ureg

; ---- 9. Mode 9, 512 x 192 in 256 colours
        ld a,51h                ; write page 0, through the window at 0000h (over the ROM,
        ld e,0                  ; so no RAM is touched)
        call ureg
        ld a,53h
        ld e,0
        call ureg
        ld c,0                  ; line y
.y0:    ld a,c
        and 31
        jr nz,.same
        ld a,c                  ; a new 16 KB part every 32 lines: 52h = y / 32 + 1
        rrca
        rrca
        rrca
        rrca
        rrca
        and 7
        inc a
        ld e,a
        ld a,52h
        push bc
        call ureg
        pop bc
.same:  ld a,c                  ; HL = (y and 31) * 512, in the window
        and 31
        add a,a
        ld h,a
        ld l,0
        ld a,c                  ; colour of the row's first block: (y / 12) * 16
        ld b,0
.div:   sub 12
        jr c,.dd
        inc b
        jr .div
.dd:    ld a,b
        add a,a
        add a,a
        add a,a
        add a,a
        ld d,16                 ; 16 blocks of 32 pixels
.blk:   ld b,32
.px:    ld (hl),a
        inc hl
        djnz .px
        inc a
        dec d
        jr nz,.blk
        inc c
        ld a,c
        cp 192
        jr nz,.y0
        ld a,52h                ; window off
        ld e,0
        call ureg
        ld a,50h                ; show page 0 in mode 9
        ld e,0
        call ureg
        ld a,41h
        ld e,9
        call ureg
        ld a,40h
        ld e,1
        call ureg
        ld a,1
        out (0FEh),a
        ld a,51h                ; page 1 through port E0h while page 0 shows
        ld e,1
        call ureg
        xor a
        out (0E1h),a
        out (0E2h),a
        out (0E3h),a
        ld c,0E0h
        ld e,0
.y1:    ld a,e
        or a
        jr z,.edge
        cp 191
        jr z,.edge
        ld a,0FFh
        out (c),a
        ld a,e                  ; diagonal bands: x + 2y
        add a,a
        inc a
        ld b,255
.p1:    out (c),a
        inc a
        djnz .p1
        ld b,255
.p2:    out (c),a
        inc a
        djnz .p2
        ld a,0FFh
        out (c),a
        jr .nxt
.edge:  ld a,0FFh
        ld b,0
.p3:    out (c),a
        djnz .p3
.p4:    out (c),a
        djnz .p4
.nxt:   inc e
        ld a,e
        cp 192
        jr nz,.y1
        ld d,0                  ; page shown
.flip:  ld b,30
        call frames
        jr nz,.fx
        ld a,d
        xor 1
        ld d,a
        ld e,a
        ld a,50h
        push de
        call ureg
        pop de
        jr .flip
.fx:    call release

; ---- Back as it was
        ld a,41h
        ld e,0
        call ureg
        ld a,40h
        ld e,0
        call ureg
        ld a,50h
        ld e,0
        call ureg
        ld a,51h
        ld e,0
        call ureg
        ld hl,quadDefault       ; the card's own quad colours
        ld de,quadCols
        ld bc,4
        ldir
        call quadLoad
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

; ---------------------------------------------------------------- helpers

; Write E to register A (ULAplus / PicoVideo / PicoVideoHDMI). BC changes.
ureg:   ld bc,ULAREG
        out (c),a
        ld b,ULADAT >> 8
        out (c),e
        ret

; Load quadCols as the four quad colours (44h = 0, then 47h four times).
quadLoad:
        ld a,44h
        ld e,0
        call ureg
        ld a,47h
        ld bc,ULAREG
        out (c),a
        ld b,ULADAT >> 8
        ld hl,quadCols
        ld d,4
.q:     ld a,(hl)
        out (c),a
        inc hl
        dec d
        jr nz,.q
        ret

; Fill BC bytes from HL with A.
fill:   ld (hl),a
        dec bc
        ld a,b
        or c
        ret z
        ld d,h
        ld e,l
        inc de
        ldir
        ret

clrDF1: ld hl,4000h
        ld bc,6144
        xor a
        jr fill

clrDF2: ld hl,6000h
        ld bc,6144
        xor a
        jr fill

; Copy the 32 attributes at DE into B rows from row A, attributes at HL.
setRows:
        push bc
        push de
        ld e,l
        ld d,h
        ld l,a
        ld h,0
        add hl,hl
        add hl,hl
        add hl,hl
        add hl,hl
        add hl,hl
        add hl,de
        pop de
        pop bc
.r:     push bc
        push de
        ex de,hl
        ld bc,32
        ldir
        ex de,hl
        pop de
        pop bc
        djnz .r
        ret

; Character A at row B, column C of the bitmap whose high byte is in scrHi.
; BC kept; DE, HL changed.
putch:  push bc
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
        ret

; Print the zero-terminated string at HL from row B, column C (scrHi's bitmap).
print:  ld a,(hl)
        or a
        ret z
        push hl
        call putch
        pop hl
        inc hl
        inc c
        jr print

; Print the zero-terminated string at HL in 64 columns from row B, column C (0-63):
; even columns in DF1, odd in DF2. HL is left on the terminating zero.
print64:
        ld a,(hl)
        or a
        ret z
        push hl
        push bc
        ld e,a
        ld a,c
        and 1
        ld a,40h
        jr z,.d1
        ld a,60h
.d1:    ld (scrHi),a
        srl c
        ld a,e
        call putch
        pop bc
        inc c
        pop hl
        inc hl
        jr print64

; Print the zero-terminated string at HL in mode 3 from line B, character C (0-31):
; colour 3 on colour 0. Each line alternates DF1 and DF2 bytes, as 64 columns does, so a
; character's left half goes in DF1 and its right half in DF2, at the same address.
printQ: ld a,(hl)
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
        ex de,hl                ; DE = the character's 8 bytes
        ld a,b                  ; HL = 4000h + line * 32 + C
        rrca
        rrca
        rrca
        and 1Fh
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
        rrca
        rrca
        rrca
        rrca
        call expand
        ld (hl),a               ; left half in DF1
        ld a,(de)
        call expand
        set 5,h
        ld (hl),a               ; right half in DF2
        res 5,h
        ld a,l
        add a,32
        ld l,a
        jr nc,.nc
        inc h
.nc:    inc de
        djnz .ln
        pop bc
        inc c
        pop hl
        inc hl
        jr printQ

; The low four bits of A, each made two (a pixel of colour 3 or 0).
expand: and 15
        push hl
        ld hl,expTbl
        add a,l
        ld l,a
        jr nc,.e
        inc h
.e:     ld a,(hl)
        pop hl
        ret

; Copy the zero-terminated string at HL to DE (80 columns: character codes).
put80:  ld a,(hl)
        or a
        ret z
        ld (de),a
        inc hl
        inc de
        jr put80

; Wait B frames (port 20h's VSync). NZ at once if a key is down.
frames: call vsync
        call keys
        ret nz
        djnz frames
        xor a
        ret

; Wait for the start of the next VSync pulse (port 20h bit 7 going low).
; Gives up after about half a second, so a missing VSync can't hang the 2068.
vsync:  push bc
        push hl
        ld hl,0
.hi:    in a,(20h)
        rla
        jr c,.lo
        dec hl
        ld a,h
        or l
        jr nz,.hi
        jr .out
.lo:    in a,(20h)
        rla
        jr nc,.out
        dec hl
        ld a,h
        or l
        jr nz,.lo
.out:   pop hl
        pop bc
        ret

; Wait for every key up, then a key down, then up again.
waitkey:
.up1:   call keys
        jr nz,.up1
.down:  call keys
        jr z,.down
release:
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

; ---------------------------------------------------------------- data

savedSP: dw 0
savedFF: db 0
scrHi:  db 40h
attr80: db 0

tblTitle:
        ds 32, TITLE
tblNormal:                      ; paper (column / 4), ink 0
c = 0
        DUP 32
        db (c / 4) << 3
c = c + 1
        EDUP
tblBright:
c = 0
        DUP 32
        db 40h | ((c / 4) << 3)
c = c + 1
        EDUP
tblFlash:                       ; FLASH, paper (column / 4), ink the opposite
c = 0
        DUP 32
        db 80h | ((c / 4) << 3) | (7 - c / 4)
c = c + 1
        EDUP

expTbl:
c = 0
        DUP 16
        db ((c >> 3) & 1) * 0C0h | ((c >> 2) & 1) * 30h | ((c >> 1) & 1) * 0Ch | (c & 1) * 3
c = c + 1
        EDUP

quadCols:    db 03h, 1Ch, 0E0h, 0FFh    ; GGGRRRBB: blue, red, green, white
quadDefault: db 00h, 0FFh, 0E0h, 0FCh   ; the card's start-up colours

palette:                        ; ULAplus: 4 CLUTs of 8 inks then 8 papers, GGGRRRBB.
                                ; Entry 0 (white) and 8 (black) carry the text.
        db 0FFh, 0BCh, 0F0h, 0E1h, 0E3h, 043h, 013h, 01Eh, 000h, 0DDh, 0F5h, 0EEh, 0EFh, 08Fh, 077h, 07Fh
        db 018h, 098h, 0CCh, 0C1h, 0C2h, 022h, 00Eh, 01Ah, 079h, 0B9h, 0D1h, 0CDh, 0CEh, 06Eh, 072h, 07Ah
        db 010h, 070h, 088h, 080h, 082h, 022h, 00Ah, 011h, 051h, 091h, 08Dh, 089h, 08Ah, 04Ah, 04Eh, 052h
        db 00Ch, 04Ch, 064h, 060h, 061h, 021h, 005h, 00Dh, 02Dh, 04Dh, 069h, 065h, 065h, 045h, 029h, 02Dh

t1a:    db "1/9 MODE 0: 32 COLUMNS (DF1)   ",0
t1b:    db "NORMAL",0
t1c:    db "BRIGHT",0
t1d:    db "FLASH",0
t1e:    db " ON  ON  ON  ON  ON  ON  ON  ON",0
t1f:    db "PICOVIDEOHDMI MODE DEMO",0
tNext:  db "PRESS A KEY FOR THE NEXT MODE  ",0
t2a:    db "2/9 MODE 1: DF2, AT 6000h      ",0
t2b:    db "THE BASIC SCREEN IS STILL IN DF1",0
t3a:    db "3/9 MODE 2: COLOUR PER LINE    ",0
t5a:    db "5/9 MODE 7: 64 COLUMNS, A COLOUR FOR EVERY CELL (DF1 AND DF2)   ",0
t6a:    db "6/9 MODE 3: QUAD COLOUR",0
t6b:    db "PRESS A KEY FOR THE NEXT MODE",0
t7a:    db "7/9 MODE 5: 80 COLUMNS BY 24 ROWS, A COLOUR FOR EVERY CHARACTER",0
t7b:    db "PRESS A KEY FOR THE NEXT MODE",0
t8a:    db "8/9 ULAPLUS: ALL 64 COLOURS    ",0
t8b:    db "PAPERS     INKS    4 CLUTS",0

lines64:                        ; row, text; 0FFh ends
        db 0, "4/9 MODE 6: 64 COLUMNS, ONE INK FOR THE WHOLE SCREEN (PORT FFh)",0
        db 2, "The TS2068's own 512-pixel mode: the even columns come from DF1",0
        db 3, "at 4000h and the odd ones from DF2 at 6000h. Port FFh bits 3-5",0
        db 4, "choose the ink, and the paper is its opposite: here the ink",0
        db 5, "steps through all eight, every half second.",0
        db 7, "ABCDEFGHIJKLMNOPQRSTUVWXYZ abcdefghijklmnopqrstuvwxyz 0123456789",0
        db 8, "!",34,"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~",0
        db 10, "On the next screen the same text gets a colour for every cell,",0
        db 11, "from DF1's and DF2's attributes: mode 7, a PicoVideo addition.",0
        db 23, "PRESS A KEY FOR THE NEXT MODE                                   ",0
        db 0FFh

        ds 64
stackTop:

        SAVEBIN "demo.bin", start, $ - start

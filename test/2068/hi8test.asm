; Mode 9 test for PicoVideoHDMI: 512 x 192, a byte a pixel (GGGRRRBB), two pages.
; Build: test/2068/build.sh. Loaded at 49152 by hi8test.bas, which CLEARs 32767.
;
; Shows only over HDMI: the 2068's own display keeps the BASIC screen. A key moves on:
;   1. Page 0, written through the memory window at 0000h (the 2068's ROM, so no RAM
;      is touched), shown in mode 9 with a blue border: all 256 colours in a 16 x 16
;      grid of blocks 32 pixels wide and 12 lines tall, colour = row * 16 + column:
;      black at the top left, white at the bottom right. Blue steps up within each
;      group of 4 blocks, red across the row, green down the screen.
;   2. Page 1, written through port E0h while page 0 stays on screen, then shown:
;      diagonal colour bands (x + 2y) inside a one-pixel white frame on all 4 edges.
;   3. The two pages swapped every half second, timed from port 20h's VSync, until a
;      key: the switch should be clean, with no half-and-half frame.
;   4. Back to BASIC.
; Interrupts stay off throughout.

        DEVICE NOSLOT64K
        ORG 49152

BORDCR  equ 23624
ULAREG  equ 0BF3Bh
ULADAT  equ 0FF3Bh

start:
        di
        ld (savedSP),sp
        ld sp,stackTop

; ---- 1. Page 0 through the window
        ld a,51h                ; write page 0
        ld e,0
        call ureg
        ld a,53h                ; window at 0000h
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

        ld a,50h                ; show page 0
        ld e,0
        call ureg
        ld a,41h                ; mode 9: 41h = 9 while 40h is non-zero
        ld e,9
        call ureg
        ld a,40h
        ld e,1
        call ureg
        ld a,1                  ; blue border
        out (0FEh),a
        call waitkey

; ---- 2. Page 1 through port E0h
        ld a,51h
        ld e,1
        call ureg
        xor a                   ; address 0
        out (0E1h),a
        out (0E2h),a
        out (0E3h),a
        ld c,0E0h
        ld e,0                  ; line y
.y1:    ld a,e
        or a
        jr z,.edge
        cp 191
        jr z,.edge
        ld a,0FFh               ; left edge
        out (c),a
        ld a,e                  ; then x + 2y for x = 1..510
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
        ld a,0FFh               ; right edge
        out (c),a
        jr .next
.edge:  ld a,0FFh               ; top and bottom lines: white
        ld b,0
.p3:    out (c),a
        djnz .p3
.p4:    out (c),a
        djnz .p4
.next:  inc e
        ld a,e
        cp 192
        jr nz,.y1
        ld a,50h                ; show page 1
        ld e,1
        call ureg
        call waitkey

; ---- 3. Swap pages every 30 frames
        ld d,0                  ; page shown
.flip:  ld b,30
.fr:    call vsync
        call keys
        jr nz,.done
        djnz .fr
        ld a,d
        xor 1
        ld d,a
        ld e,a
        ld a,50h
        push de
        call ureg
        pop de
        jr .flip
.done:  call keys                ; wait for the key to be let go
        jr nz,.done

; ---- 4. Back as it was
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
        ld a,(BORDCR)
        rrca
        rrca
        rrca
        and 7
        out (0FEh),a
        ld sp,(savedSP)
        ei
        ret

; Write E to register A (ULAplus / PicoVideo / PicoVideoHDMI). BC changes.
ureg:   ld bc,ULAREG
        out (c),a
        ld b,ULADAT >> 8
        out (c),e
        ret

; Wait for the start of the next VSync pulse (port 20h bit 7 going low).
; Gives up after about half a second, so a missing VSync can't hang the 2068.
vsync:  push bc
        push hl
        ld hl,0
.hi:    in a,(20h)
        rla
        jr c,.lo
        dec hl                  ; in the pulse now: wait for it to end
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

        ds 64
stackTop:

        SAVEBIN "hi8test.bin", start, $ - start

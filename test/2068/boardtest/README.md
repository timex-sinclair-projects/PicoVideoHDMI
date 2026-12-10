# Board test

`picovideohdmi-test.tap` runs on a TS2068 with this card, by itself, in 6 minutes
22 seconds. It shows every mode and register the card shares with PicoVideo 4.6,
then mode 9 through both of its routes, and then reads fifteen checks back from
the card. Watch the HDMI screen: the 2068's own display can't show most of it.

- **SPACE** starts, **N** skips to the next scene, **P** pauses, **R** goes back
  to the start screen.
- Load it with `LOAD ""`. The loader is BASIC; the program loads at 32768 and
  doesn't return.

It is PicoVideo's board test (`examples/demo` in
[PicoVideo](https://github.com/timex-sinclair-projects/PicoVideo), built there
with `build.py --test`), adapted to this card. That one passed all fifteen
checks on a PicoVideo board on 10 December 2026. This one passed all fifteen on
this card, on a TS2068, on 10 December 2026. In ZEsarUX, which has no
PicoVideo, every check shows FAIL and the intro shows NONE; that's expected.

## Build

```
python3 build.py
```

Needs sjasmplus, zmakebas and z88dk's `z88dk-zx0`, on the PATH, in `~/bin` or
in `~/z88dk/z88dk/bin`. The screens are drawn by `screens.py` with the card's
own 80-column font, read from `tsVidHdmiAudio/globals.c`. Working files go in
`build/`, which git ignores.

## The scenes

| Time | Scene | What to see on HDMI |
| --- | --- | --- |
| 0:00 | Opening | Mode 3, quad color, with its four colors cycling |
| 0:16 | Intro | The version the card reports in `$7F`: 4.6 |
| 0:38 | Photo colors | The 8 colors, normal and BRIGHT |
| 0:58 | Speccy Black | `$42` off and on: the box goes gray, then black |
| 1:16 | Border | All 8 colors, then stripes, and FLASH |
| 1:36 | Mode 1 | DF2 and DF1 swapped with port FFh |
| 1:52 | Mode 2 | Hi-color |
| 2:12 | Mode 6 | 64 columns, the ink stepping through the eight |
| 2:28 | Mode 7 | 64 columns with attributes |
| 2:46 | Mode 5 | 80 × 24 text, a color for every character |
| 3:08 | Font | The 80-column font reloaded through `$44`–`$46`: bold, flipped, slanted, plain |
| 3:26 | Quad | Mode 3 picture, through four sets of colors |
| 3:48 | ULAplus | 64 entries loaded, then turning; the border follows entry 12 |
| 4:20 | Mirror | `$43`: 64 columns drawn line by line through DF1's addresses |
| 4:38 | Pinned | `$41` = 5 holds mode 5 while port FFh changes; then an amber palette |
| 4:56 | Mode 9 | See below |
| 5:20 | Read it back | Fifteen checks |
| 5:44 | Sound | The AY's tone A plays a tune, over HDMI |
| 5:58 | Ending | Holds until R |

**Mode 9.** A title card in mode 0 while page 0 is drawn behind it, through the
memory window: `$53` = 00h, and `$52` stepping from 1 to 6 as the program writes
the whole page to the ROM at 0000h. Then, with a blue border:

1. Page 0: all 256 colors in a 16 × 16 grid, black at the top left, white at
   the bottom right.
2. Page 1, drawn through port E0h while page 0 is on show: diagonal bands in a
   white frame. On the top line, pixels 0–7 are red and 8–15 green, and the
   bottom-right pixel is red: the marks the address wraps leave.
3. The two pages swapping every half second. No frame should be half one page
   and half the other.

The 2068's speaker buzzes while page 1 is drawn: it takes each `OUT E0h` as an
`OUT FEh` too.

## The checks

Each is read back from the card through `FF3Bh` as it runs.

| Check | Passes when |
| --- | --- |
| Reports 4.6 | `$7F` reads 46h |
| Register select | `BF3Bh` reads back the register number |
| ULAplus color | palette entry 20 reads back |
| ULAplus switch | `$40` reads back |
| Mode pin | `$41` reads back |
| Mirror switch | `$43` reads back |
| Quad color | a quad color, written and read through the index |
| Font memory | a font byte, written and read through the index |
| Video memory | a byte written to 57FFh reads back from the screen copy (`$48`) |
| Mirrored write | with `$43` on, a write to 57FFh reaches 77FFh in the copy, not 57FFh |
| Port F4 paging | with chunk 2 paged to the dock, a write to 57FFh doesn't reach the copy |
| Megabank owner | with a Megabank bank owning chunk 2, likewise |
| Mode 9 pages | `$50` and `$51` read back |
| Memory window | `$52` and `$53` read back as written (A5h and 5Ah, which leave the window off) |
| Video copy is 16K | the screen copy's index wraps at 4000h |

## What changed from PicoVideo's test

- **Memory window.** PicoVideo has none, and its check passes when `$52` and
  `$53` read FFh. Here it passes when they read back, so it fails on PicoVideo.
  Page 0 of mode 9 is drawn through the window instead of port E0h, so both
  routes are tested. `$52` and `$53` are reset with the rest before each scene.
- **The address-wrap writes go E1h, E2h, then E3h.** PicoVideo's test writes E3h
  before E2h. This firmware checks the address against the page only when E3h is
  written, so E2h last would point port E0h past the end of page 1 (issue #1).
- **Unchanged:** the version check (the card reports 46h, the PicoVideo version
  it matches) and the 16K wrap (the card's screen copy is 16K, as PicoVideo's
  now is).
- **One build.** PicoVideo's source also builds its 4.6 feature demo without
  mode 9; that's left out here, along with its narration script.
- **The mirror buffer is at E500h,** not E400h, as the code is longer. It ends
  at FD00h, 240 bytes below the stack. The build checks both.
- The text says HDMI, RP2350 and "the card" where it said VGA and PicoVideo, the
  color screen names registers `$54` and `$55`, and the sound scene says the
  card plays the AY.

## Not covered

- Gamma (`$54`) and the normal level (`$55`): writing either saves it to the
  card's EEPROM, so the test leaves them alone.
- The beeper over HDMI: the sound scene plays only the AY. The border stripes
  don't touch the speaker bit.
- Port 20h's sync bits and port 21h.
- The memory window at 80h or C0h, and in parts of page 1.

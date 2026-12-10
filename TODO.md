# To do

## Waiting on the BOOTSEL switches
- Flash the power-follow build (HDMI off when the 2068 is off). Check that the card still
  answers over USB, and takes a 1200-baud reflash, with the 2068 on and off.
- Run `test/2068/df2hicol` over HDMI.
- Commit the power-follow changes once they work.

## Compatibility with PicoVideo
Checked against PicoVideo 4.6 on 10 December 2026: see "Compatibility with PicoVideo"
in the README. To close the gaps:
- Mode 3, quad colour, with its colours in `$47` (index in `$44`).
- `$42` Speccy Black, switchable; bright black dark grey when it's off.
- `$43`: writes to DF1's addresses go to DF2.
- `$44`/`$45`/`$46`: load a font for 80 columns.
- `$40`: decide whether any non-zero value turns the palette on, as PicoVideo does.
- Reads (`IN`) from BF3Bh, FF3Bh (including `$7F`, the version), 20h (VSync/HSync) and
  21h. The card only listens today: first check with the card's hardware that core 1
  can drive D0–D7 during an `IN` to those ports, and in time.
- Maybe the photo palette's normal colours (red and green 5 of 7).
- Test each on a 2068 with a TAP, like `test/2068/df2hicol`.

## 512x192 mode with 256 colours, two pages
- 512x192 at one byte per pixel (RGB332), 96 KB a page, two pages (192 KB) for double
  buffering: one page is shown while the 2068 draws the other.
- Selected and controlled through a port of our own, alongside PicoVideo's (for example
  new ULAplus-style registers next to `$40`/`$41`). Never an unused port FFh value: the
  real SCLD would show rubbish on the 2068's own display.
- Writing: a memory window, where writes to (say) C000h-FFFFh also go into one 16 KB part
  of a page, chosen by a register. LDIR and PUSH work. A full screen takes about
  0.15-0.5 s. A port with an auto-incrementing address as a second route (OTIR, about
  0.6 s a screen).
- Registers: page shown, page written, which 16 KB part the window writes to, window on
  or off.
- Draw it like 64-column mode: 512 pixels at the native width, 64-pixel border either
  side, each line twice.
- A test TAP that draws into both pages and flips between them.

## Gamma (and brightness)
- The HDMI output is RGB332 today. HSTX turns each 3-bit (or 2-bit) value into fixed,
  evenly spaced levels, so there is nothing in between to correct with.
- To adjust gamma, send RGB565 (or RGB888) to HSTX and look every colour up in a table
  built from the gamma setting. All colours already come from tables, so the drawing
  code changes little. The line buffer doubles to 1280 bytes, and drawing a line costs
  roughly twice as much, which is still small.
- Then gamma, and perhaps brightness and contrast, become a register write and a table
  rebuild. Keep the setting in flash so it survives power-off.

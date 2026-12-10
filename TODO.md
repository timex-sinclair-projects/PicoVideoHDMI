# To do

## Compatibility with PicoVideo
Checked against PicoVideo 4.6 on 10 December 2026: see "Compatibility with PicoVideo"
in the README. Everything there is done. Left:
- Maybe the photo palette's normal colours (red and green 5 of 7).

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

# To do

## Waiting on the BOOTSEL switches
- Flash the power-follow build (HDMI off when the 2068 is off). Check that the card still
  answers over USB, and takes a 1200-baud reflash, with the 2068 on and off.
- Run `test/2068/df2hicol` over HDMI.
- Commit the power-follow changes once they work.

## Compatibility with PicoVideo
One goal is to replace the current PicoVideo, so a 2068 program written for it must work
unchanged. Go through `../picovideo` (firmware, `docs/features.md`, the manual) and
check each feature here:
- Ports: FFh, FEh, F4h, Megabank FDh/FCh, ULAplus BF3Bh/FF3Bh, and registers `$40` and
  `$41` (`$41` = 0 follows port FFh, `$80` forces mode 0, otherwise the low nibble).
- Extra modes: 3 (quad colour, linear DF1+DF2), 5 (80 columns), 7 (64 columns with
  attributes).
- Speccy Black (no bright black).
- Writing DF2 through the DF1 address range for 64 columns (mirrored memory).
- The photo palette (`palette_profile.h`, normal colours at about half of BRIGHT).
- Any other settings PicoVideo keeps, and how a program changes them.
Write the result into the README, as a list of what matches and what doesn't.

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

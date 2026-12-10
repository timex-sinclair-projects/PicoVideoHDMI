# To do

## Compatibility with PicoVideo
Checked against PicoVideo 4.6 on 10 December 2026: see "Compatibility with PicoVideo"
in the README. Everything there is done. Left:
- Maybe the photo palette's normal colours (red and green 5 of 7).

## Gamma (and brightness)
- The HDMI output is RGB332 today. HSTX turns each 3-bit (or 2-bit) value into fixed,
  evenly spaced levels, so there is nothing in between to correct with.
- To adjust gamma, send RGB565 (or RGB888) to HSTX and look every colour up in a table
  built from the gamma setting. All colours already come from tables, so the drawing
  code changes little. The line buffer doubles to 1280 bytes, and drawing a line costs
  roughly twice as much, which is still small.
- Then gamma, and perhaps brightness and contrast, become a register write and a table
  rebuild. Keep the setting in flash so it survives power-off.

# To do

## Compatibility with PicoVideo
Checked against PicoVideo 4.6 on 10 December 2026: see "Compatibility with PicoVideo"
in the README. Everything there is done. Left:
- Maybe the photo palette's normal colours (red and green 5 of 7).

## Gamma (and brightness)
- The output is RGB565 since 10 December, and every colour comes from 3-bit levels
  through one function, `px565()` in `colors.c`: level / 7 of full brightness today.
- Gamma: replace that straight line with a curve (and maybe a brightness or contrast
  setting), set through a register, rebuild the tables, keep the setting in flash so it
  survives power-off.
- This also covers PicoVideo's photo-palette levels: they become a choice of curve.

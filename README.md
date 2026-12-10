# PicoVideo HDMI

TS2068 video over HDMI, with HDMI sound, from an RP2350. It runs on the
[OpenSpand card](https://github.com/timex-sinclair-projects/openspand-smd) plugged into
the TS2068's rear expansion bus. The card watches the Z80 bus, keeps its own copy of the
screen, and sends 640 × 480 at 60 Hz over HDMI.

It starts from Jeff's HDMI sketch for the same card. His version, as received, is the
first commit. That version ran out of time per line once HDMI sound was added; this one
draws every TS2068 mode, plays the beeper and AY, and uses about half of one core.

> **Early work.** It has been tested on one card and one TS2068 (below). The 2068's
> beeper and AY sound chip both play over HDMI.

## What was tested

On 9 December 2026, with an OpenSpand card (RP2350B) and an HDMI TV:

**On a TS2068:**
- the copyright screen at power-on
- `BORDER`, `PAPER`, `INK`, `FLASH`, `BRIGHT`, `PLOT` and `DRAW`
- 64-column mode (`OUT 255,6`) and back to mode 0
- a fast `BORDER` loop, with no writes missed
- ULAplus: 16 palette entries set from BASIC, including the border
- beeper sound over HDMI: key clicks, `BEEP`, and a scale of `BEEP`s
- AY sound over HDMI, from BASIC's `SOUND`: tones, noise and envelopes
- HDMI following the 2068's power (10 December): no signal while the 2068 is off, the
  picture back when it's switched on, and reflashing over USB with the 2068 on and off
- DF2 and hi-colour, driven by the 2068 (10 December), with `test/2068/df2hicol`: the
  same three screens over HDMI as on the 2068's own display
- mode 9, 512 × 192 in 256 colours (10 December), with `test/2068/hi8test`: a page
  written through the memory window at 0000h, a page written through port E0h while
  the other is shown, and the two swapped every half second without tearing

**On USB alone, with the sketch's test screens:**
- every mode: DF1, DF2, hi-colour, 64 columns, 64 columns with attributes, 80-column text
- ULAplus colours
- the 1 kHz tone, with 1 and with 4 samples per packet

Not tested yet:
- 64 columns with attributes, driven by the 2068
- the Megabank and port F4 paging logic
- other cards, other 2068s, other displays

## Compatibility with PicoVideo

One goal is to replace PicoVideo, so a program written for it should work here unchanged.
This compares the sketch with PicoVideo's firmware (`timex-sinclair-projects/picovideo`,
version 4.6, `SOFTWARE_VER` 46h), checked on 10 December 2026 by reading both sources.

**The same:**
- Port FFh: modes 0, 1, 2, 3, 6 and 7, and the 64-column colours (BRIGHT off, paper the
  complement of ink). Mode values with no renderer show DF1 on both.
- Port FEh border, and port F4h paging away chunks 2 and 3.
- Megabank: `OUT FDh` selects a register, `OUT FCh` writes OWN2 and OWN3, low byte of the
  port only, 1–253 means a bank owns the chunk.
- ULAplus: `BF3Bh` selects, `FF3Bh` writes the 64 palette entries, `$40` and `$41`.
  `$41` = 0 follows port FFh, `$80` forces mode 0, otherwise its low nibble is the mode.
  Ink, paper and the four CLUTs from attribute bits 6–7, border from CLUT 0's paper,
  no FLASH while ULAplus is on.
- 80 columns (mode 5): 24 rows of 80 characters at 4000h, attributes at 4000h + 1920
  (4780h), the VGA 8×8 font, no border.
- FLASH swaps every 32 frames.
- Mode 3, quad colour: two bits a pixel, top bits first. DF1 and DF2 are each in plain
  linear order, 32 bytes a line, and each line alternates their bytes, DF1 first, as 64
  columns does. The four colours (GGGRRRBB) are written through `$44` (index) and `$47`.
- `$42`, Speccy Black: non-zero (the default, as PicoVideo's "photo palette" build)
  shows bright black as black; 0 shows it dark grey.
- `$43`: while non-zero, writes to DF1's addresses go to DF2, for 64 columns without
  moving BASIC.
- `$44`, `$45`, `$46`: load the 80-column font, eight bytes a character, the index
  moving on after each byte.
- `$40`: any non-zero value turns the palette on.
- All of these go back to their defaults when the 2068 is switched off.
- Reading back with `IN`, as PicoVideo answers it:
  - `BF3Bh`: the register number
  - `FF3Bh`: the selected palette entry, `$40`, `$41`, `$43`, the font (`$46`), the
    quad colours (`$47`), the screen copy (`$48`), with the index moving on after each
    of those three, and the version in `$7F` (46h, the PicoVideo version matched).
    Other registers read FFh.
  - port 20h: VSync in bit 7 and HSync in bit 6, low during the pulse, and bit 0 set
    once anything has been written to the port. PicoVideo reads its VGA sync pins;
    here they come from the HDMI timing (the same 640 × 480 at 60 Hz), to about a
    microsecond.
  - port 21h: the last byte written to it.

Tested on a 2068 over HDMI on 10 December with `test/2068/pvcompat`: mode 3 with its own
colours, Speccy Black off and on, 64 columns through `$43`, 80 columns with a new letter
loaded, and the palette turned on with `$40` = 2. Reading back tested the same day
with `test/2068/pvread`, a BASIC program that checks each read.

Nothing on the list from PicoVideo 4.6 is missing now.

**Different, but no program should notice:**
- Normal (not BRIGHT) colours: here red and green are at level 4 of 7 and blue 2 of 3.
  PicoVideo's photo palette uses red and green 5 of 7.
- Mode 9 (`VID_HIRES8`) and ports E0h–E2h: PicoVideo reserves them for an 8-bit mode
  it never finished (it stores the bytes but shows DF1). Here they are the 512 × 192
  mode below, so nothing written for PicoVideo can depend on them.
- Port 20h writes: PicoVideo keeps the byte and sets a status bit, but nothing else
  uses it.

## Mode 9: 512 × 192 in 256 colours, two pages

A mode of this card's own, on the mode number and ports PicoVideo reserved for it.
512 × 192 pixels, a byte a pixel, in two pages of 96 KB, so a program can draw one while
the other is shown.

| What | How |
| --- | --- |
| Turn it on | register `$41` = 9 while `$40` is non-zero (`OUT 48955,65: OUT 65339,9`, then `OUT 48955,64: OUT 65339,1`). `$41` = 0 goes back. |
| Pixels | GGGRRRBB, the colour byte ULAplus and PicoVideo use. Line *y* starts at *y* × 512, top line first. |
| Page shown | `$50`, 0 or 1. A change shows from the next whole frame, so there's no tearing. |
| Page written | `$51`, 0 or 1, for both routes below. |
| Through a port | set the address with `OUT E1h` (bits 0–7), `E2h` (8–15) and `E3h` (16–17), then `OUT E0h` each byte. The address moves on after each, and wraps at 96 KB. With OTIR a full page takes about 0.6 s. |
| Through memory | `$52` = *n* (1–6) and every memory write to the 16 KB that starts at `$53` (00h, 80h or C0h) also goes to part *n* − 1 of the page: lines 32(*n* − 1) to 32*n* − 1. `$52` = 0 turns it off. |
| Border | the normal BORDER colour, all round. |
| Registers | `$50`–`$53`; `$54` is gamma (see below). |

The window at 0000h (the default) catches writes to the 2068's ROM, which ignores them,
so a program can fill the page with LDIR or PUSH without giving up any RAM. Writes are
picked up only while that memory is the 2068's own, not paged to the dock, EXROM or a
Megabank bank. `$50`–`$53` read back through `FF3Bh`. The pages take 192 KB of the card's
RAM, and go back to black when the 2068 is switched off. `test/2068/hi8test.asm` shows
both routes.

`test/2068/boardtest` is PicoVideo's board test adapted to this card: every mode and
register shared with PicoVideo 4.6, mode 9 through both routes, and fifteen checks read
back from the card, in six and a half minutes. It hasn't run on a card yet.

## Gamma

Every colour starts as a level of 0–7 (0–3 for standard blue) and goes out as
255 × (level / 7)<sup>gamma</sup>. Gamma 1.0 is a straight line; more darkens the levels in
between, less lightens them; black and full brightness stay put. The range is 0.5 to 3.0
in steps of 0.1. It starts at 1.3 until a value is saved.

- From the 2068: register `$54` holds gamma × 10, for example
  `OUT 48955,84: OUT 65339,22` for 2.2. It reads back through `FF3Bh`.
- Over USB: `[` and `]` step it by 0.1, and the status line shows it.
- It is kept in the card's settings EEPROM (a 24C32 at 50h on I2C1, GPIO42/43, at
  0FF0h–0FF3h, with the normal level), written once a new value has stood for 2 seconds. The EEPROM, unlike the
  RP2350's flash, can be written without stopping the video. Without the EEPROM the
  status line says so and gamma starts at 1.3 each time.

Checked on a 2068 on 10 December: the normal white paper of the BASIC screen darkens and
lightens with the setting, and a value survives a restart.

### Normal colours

Normal (not BRIGHT) colours have every channel that's on at one level, out of 255 for
BRIGHT, before gamma. It's register `$55` (`OUT 48955,85: OUT 65339,n`), `{` / `}` over
USB in steps of 5, and kept in the EEPROM next to gamma. It starts at 182, 5/7, the level
of PicoVideo's photo palette, and gamma starts at 1.3, which puts normal colours at
about 64% of BRIGHT (164) for a clearer step on displays that flatten it. These are
starting values until the output is measured with an HDMI capture. For comparison:

| Level | Share of BRIGHT | Where from |
| --- | --- | --- |
| 146 | 57% | this card until 10 December (4/7) |
| 182 | 71% | PicoVideo's photo palette (5/7), the default |
| 205 | 80% | measured from a Spectrum's colour bars |

`test/2068/bars.bas` draws each colour normal then BRIGHT, with the settings on the
bottom line. A monitor in a "vivid" or "dynamic" picture mode can push normal blue, green
and cyan to full: on one, at 182 they matched BRIGHT; at 100 they showed two shades, so
the card was right and the monitor was flattening them. Use a standard or sRGB mode.

## Connecting it to a TS2068

The card's ZX81 edge fits positions 4–26 of the 2068's rear connector, which are the
ZX81/TS1000-compatible pins (TIMEX Technical Memo #6). ZX81 position *n* is 2068
position *n* + 3, and the key slots line up at 2068 position 6.

- **Power the 2068 off** before plugging the card in or out.
- **Two fingers carry 5 V:** the card ties the ZX81's ~RAMCS and ~ROMCS positions to
  5 V. On the 2068 these land on DZIN (5A) and DZOUT (26B), which the 2068 leaves
  unconnected. Don't use the card alongside another peripheral that chains through
  DZIN and DZOUT.
- **USB can stay connected:** bus power and USB power are joined through diodes.
- **The card drives the bus only to answer an `IN`** from BF3Bh, FF3Bh, 20h or 21h. It
  puts the answer on D0–D7 at 3.3 V, which the Z80 reads as high, and lets go as soon
  as RD rises (at most about 4 µs). Everything else it only listens to.
- **HDMI follows the 2068's power.** With USB connected the card stays up when the 2068
  is off, so it watches the Z80 clock instead (GPIO 40, sampled 256 times every 50 ms).
  After 200 ms without a clock it turns the HDMI pins off, so the TV reports no signal,
  and resets the screen copy, the palette and the registers to how a 2068 starts. After
  200 ms of clock it turns them back on. Key `v` keeps HDMI on regardless.
- **After the card restarts with the 2068 running** (a reflash, say), it shows mode 0
  until the 2068 next writes port FFh, as it can't read back what was set before.

## How it works

| Core | Job |
| --- | --- |
| Core 1 | The bus, in `busSnoop.c`, with interrupts off so nothing can make it miss a write. It waits for each Z80 write and reads address and data straight off the GPIOs. |
| Core 0 | Video and sound, run from the per-line DMA interrupt at top priority, plus USB. They take about 47–51% of the core with the beeper and AY on, depending on the mode. |

**What core 1 acts on:**
- memory writes to 4000h–7FFFh, which go into the screen copy unless port F4 or a
  TS-2068 Megabank bank has paged that chunk away
- port FFh (video mode, 64-column colour)
- port FEh (border, and the beeper and MIC bits)
- port F4h (paging)
- ports F5h and F6h (the AY)
- ports FDh and FCh (Megabank)
- the ULAplus ports BF3Bh and FF3Bh, with PicoVideo's registers 42h–47h
- PicoVideo's ports 20h and 21h
- `IN` from BF3Bh, FF3Bh, 20h and 21h, which it answers

Port handling follows PicoVideo 4.6.

**What the video interrupt keeps ahead of DMA:**
- each line's blanking and data island (the HDMI packet), 8 lines ahead
- the 240 picture lines, 24 lines ahead, each sent twice

Pixels are RGB565, two bytes each. Packets that never change are encoded once, and audio
packets are encoded with lookup tables.

## Results

Measured at 252 MHz. Each rendered line has 63.5 µs, because it goes out twice.

| Mode | Jeff's version: render a line, no sound | RGB332, with sound (9 Dec) | RGB565, with sound (10 Dec) |
| --- | --- | --- | --- |
| 32 columns | 17 µs | 5.0 µs | 10.2 µs |
| 64 columns | 26 µs | 5.0 µs | 11.1 µs |
| 64 columns, attributes | 27 µs | 5.7 µs | 11.5 µs |
| 80 columns | 31 µs | 7.8 µs | 11.9 µs |
| 80 columns, ULAplus | 37 µs | 7.8 µs | not measured |
| Mode 9, 512×192 in 256 colours | none | none | 13.0 µs |

The RGB565 figures are the worst line in a second, from the status line, with the
sketch's test screens (mode 9 with `hi8test` on a 2068). Core 0's load went from about
43% to 47–51% with the change, 54% in mode 9.

The HDMI work for each output line averages about 3.5 µs. Its worst case is 7 µs, and it
is due 254 µs later. No line or packet went out late in any test. Optimizing at -Os (the
Arduino default) or at -O2 gives the same numbers.

## What changed from Jeff's version

1. **RGB565 pixels, two bytes each, instead of RGB888 at four.** A line is 1,280 bytes,
   not 2,560. (Until 10 December it was RGB332 at one byte, but that leaves the encoder
   no levels between the 2068's: white only reached 224 of 255, and there was no room
   for gamma.) Every colour starts as 3-bit levels (2-bit for standard blue), as the
   2068, ULAplus and PicoVideo define them, and becomes RGB565 in one function,
   `px565()`, each level a fraction of full brightness (level / 7, or / 3). Jeff's 9-bit
   ULAplus blue is kept in `ulaColors`; its lowest bit, always 0, isn't used.
2. **Colours are worked out once per attribute, not once per cell.** Two 256-entry tables
   hold, for each attribute byte:
   - the paper colour in both halves of a word, one table per flash phase
   - ink XOR paper

   Two pixels are `paper ^ (diff & mask[two bits])`. The tables are rebuilt only when the
   palette changes, which takes about 46 µs, once.
3. **Cheap data islands:**
   - packets that never change are encoded once at start-up
   - audio packets are encoded with lookup tables (the `_fast` functions in
     `hdmi_packet.h`), which `test/test_fast.c` checks against the reference encoder
   - nothing on the per-line path calls into flash
4. **Bus snooping:** the TS2068 bus is watched on core 1, with video on core 0.

**Behaviour fixed along the way:**
- **ULAplus paper colours** now use the attribute's CLUT (bits 6–7). They always came
  from CLUT 0.
- **The line ring** is 40 lines, so 240 divides it. With 32, the bottom 16 lines shared
  buffers with the top 16. Both are border, so it didn't show.
- **Mode 2 (`VID_HIRES`)** is TS hi-colour: the DF1 bitmap, with an attribute for each
  bitmap byte at the same place in DF2.

## Sound

`gAudioSource` selects the sound. Key `a` steps through the four sources:

| Value | Source |
| --- | --- |
| 0 | silence |
| 1 | 1 kHz test tone |
| 2 | samples pushed with `hdmiAudioPush(left, right)` |
| 3 | the 2068's beeper and AY (the default) |

**The beeper:**
- Core 1 stamps each change of port FEh's speaker bit (bit 4) and MIC bit (bit 3) with
  the microsecond timer, and queues it.
- Each 48 kHz sample is the average level over its 20.8 µs window, taken 3 ms behind
  real time so every change in the window has arrived. The speaker bit counts four
  times as much as the MIC bit.
- A high-pass filter at about 30 Hz takes out the DC level, as the 2068's output
  capacitor does.
- The timer and the HDMI audio clock both run from the card's crystal, so the 3 ms
  delay doesn't drift.

**Source 2** reads a 1,024-sample ring that is filled at 48 kHz. It plays silence and
counts underruns when the ring runs dry.

**The AY sound chip:**
- Core 1 stamps each AY register write (OUT F5h selects the register, OUT F6h writes
  it) and queues it, the same way.
- `ay.h` emulates the AY-3-8912 at its own internal rate: the 2068's 1.764 MHz AY clock
  divided by 8, 220.5 kHz. It covers the three tone channels, noise, all 16 envelope
  shapes, the mixer, and the chip's 16-step volume curve.
- Each 48 kHz sample averages the 4 or 5 AY steps inside it, so high notes don't fold
  back as harsh lower tones.
- Writes are applied at their moment, 3 ms behind real time, and the AY is mixed with
  the beeper before the high-pass filter.
- `test/test_ay.c` checks pitches, every envelope shape, envelope speed, noise and the
  mixer on the host.

## Build and flash

Board: Generic RP2350, chip variant RP2350B, 16 MB flash, with the
[arduino-pico](https://github.com/earlephilhower/arduino-pico) core.

```bash
arduino-cli compile -b "rp2040:rp2040:generic_rp2350:variantchip=RP2350B,flash=16777216_0" tsVidHdmiAudio
```

The card doesn't need its BOOTSEL or RUN buttons to be reflashed. Opening its USB serial
port at 1200 baud drops it into BOOTSEL, and then `picotool load -x` (or the Arduino
upload) writes the new firmware.

**Status line:** USB serial at 115200 prints, once a second:
- the mode, ULAplus state and border colour
- the audio source, and beeper changes and AY writes per second
- bus writes per second: all, screen, I/O
- the worst line render and slot fill
- video load on core 0
- frames per second, and late counts

**Keys:**

| Key | Does |
| --- | --- |
| 1–5 | Jeff's test screens, drawn over whatever the 2068 shows |
| h | hi-colour test screen |
| t / f | ULAplus on / off |
| a | next audio source |
| p | audio packing: 1 or 4 samples a packet at least |
| b | the last 32 I/O writes from the 2068 |
| g | the bus pins' current levels |
| v | HDMI always on, or following the 2068's power (the default) |
| [ / ] | gamma down / up by 0.1, kept in the EEPROM |

The host tests, for the packet code and the AY:

```bash
cc -std=c11 -O2 -Wall -o /tmp/test_fast test/test_fast.c && /tmp/test_fast
```

```bash
cc -std=c11 -O2 -Wall -o /tmp/test_ay test/test_ay.c && /tmp/test_ay
```

## License

MIT, like PicoVideo.

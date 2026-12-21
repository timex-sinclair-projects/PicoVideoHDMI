# PicoVideo HDMI KiCad project

**A first design, 21 December 2026: not reviewed, not ordered.** It follows
[the board proposal](../docs/board-proposal.md): an RP2354B with 8 MB of QSPI
PSRAM, a buffered 2068 bus, HDMI and USB-C on the right edge, on the TS-Pico v3
and Megabank card. It is built with the Megabank's script pipeline
(TS-2068-Megabank, revision 2, `hardware/scripts/`), itself v3's, copied here and
renamed `pvhdmi`.

**Routed:** all 151 nets, DRC clean (0 violations, 0 unconnected), ERC clean but
for one expected warning (below). 1,369 tracks and 308 vias: 1.83 m of top
copper, 1.88 m of bottom; In1 is solid ground and In2 solid +3V3. Freerouting
closes it on the first attempt, about 6 minutes, with the HDMI lines
pre-routed. Every BOM line has an LCSC number (`fab/jlcpcb/`).

![Top](renders/top.png)

![Bottom, seen from underneath](renders/bottom.png)

## Form factor

The same card as v3 and the Megabank, so the three share the extender, brackets
and standoffs:

| Item | Value |
|---|---|
| Board | 130.00 x 64.25 mm, 1.6 mm, 4 layers: F.Cu, In1 GND, In2 +3V3, B.Cu |
| Body | 130.00 x 56.00 mm |
| Tongue | 83.66 x 8.25 mm, left edge 18.48 mm from the board's left edge, 1 mm chamfers |
| Fingers | `TS2068_EdgeConnector_2x32`, 32 positions at 2.54 mm, 31 a side, key slot at position 6 |
| Holes | M3 at (5, 5), (113.6, 4.2), (5, 51), (112, 51.5): v3's |
| Right edge | J2 HDMI (y 14-30 mm) above J1 USB-C (y 39-49 mm), both opening to the right |

"Right" is as the family uses it: seen from the top, fingers at the bottom.

## Sheets

| Sheet | Generator | Contents |
|---|---|---|
| `pvhdmi.kicad_sch` | by hand | Root: four sheets, flat, global labels |
| `interface.kicad_sch` | `gen_interface.py` | P1 fingers; U1/U2 address buffers (always on: BA0-BA15); U3 data buffer (A = board, B = bus; DIR = ANS, /OE = nDOE); U4 strobes and /CLK in; U5 74LVC1G02, nDOE = NOR(nRD_L, ANS); R1 ANS pull-down |
| `mcu.kicad_sch` | `gen_mcu.py` | The Megabank's core with its designators: U20 RP2354B (flash inside), U23 1.2 V LDO for DVDD, crystal, USB-C J1, RUN, BOOTSEL, SWD pads TP1-TP3; U21 APS6404L PSRAM on QSPI CS1 (GPIO47), R29 its CS pull-up; TP4 on spare GPIO39 |
| `video.kicad_sch` | `gen_video.py` | J2 HDMI-019S; R41-R48 270 R in series with the HSTX pins; U40 TPD12S016 (TMDS ESD, DDC and HPD level shift, connector 5 V switch), R49 HDMI_EN pull-up; U41 24C32 settings EEPROM with R50/R51 |
| `power.kicad_sch` | `gen_power.py` | +5V diode-OR (edge, USB), TLV1117LV33 for +3V3 |

`gen_symbols.py` writes `lib/pvhdmi.kicad_sym` (the edge connector, v3's, and the
TPD12S016) and the HDMI receptacle's footprint,
`lib/pvhdmi.pretty/HDMI_A_SOFNG_HDMI-019S`, from EasyEDA's footprint for C111617.
`parts.py` maps value and footprint to MPN and LCSC number.

### GPIO map

The OpenSpand card's, so today's firmware runs with new pin definitions only.

| GPIO | Net | |
|---|---|---|
| 0-7 | SD0-SD7 | data, through U3 |
| 8-11 | BA0-BA3 | |
| 12-19 | HSTX | CK-, CK+, D0-, D0+, D1-, D1+, D2-, D2+ (the firmware's `hstx_lane`, `hstx_minus`) |
| 20-31 | BA15-BA4 | reversed: one RBIT recovers A4-A15 |
| 32 | ANS | answer an `IN`: U3's direction, and its enable through U5. R1 pull-down |
| 33-38 | nMREQ_L, nIORQ_L, nRD_L, nWR_L, nRESET_L, nM1_L | through U4 |
| 39 | GP39 | spare, on TP4 |
| 40 | nCLK_L | the 2068's /CLK through U4: the firmware's power detect |
| 41 | HPD | from U40 |
| 42, 43 | EE_SDA, EE_SCL | I2C1: the settings EEPROM at 50h |
| 44, 45 | DDC_SDA, DDC_SCL | I2C0: EDID, through U40 |
| 46 | HDMI_EN | U40's LS_OE and CT_HPD, R49 pull-up (on by default) |
| 47 | PSRAM_CS | QMI CS1n, R29 pull-up |

### Decisions taken here

- **The core stays where v3 and the Megabank put it** (U20 at (62, 26), 90°), so
  their crystal, DVDD and fan-out pre-routes carry over unchanged. The proposal
  had the chip moving towards the HDMI receptacle; that would have meant redoing
  those pre-routes. The cost is longer HSTX lines, about 55 mm. At 640 x 480 the
  TMDS bit rate is 252 Mbit/s, so that length is not a problem in itself; they
  are routed by hand (below).
- **U21, the PSRAM, takes the Megabank's flash position** by the chip's QSPI pins.
  The RP2354B's own flash is on QSPI CS0 inside the package; U21 shares the QSPI
  pins on CS1 (GPIO47), as v3's optional U22 does.
- **U3 is turned round:** its A side is the board's and its B side the bus's, so
  DIR high (`ANS`) drives the bus. U5 enables it whenever /RD is high (bus to
  board, so write data is on the GPIOs before /WR falls) and while `ANS` is high.
- **HDMI_EN is pulled up,** so the HDMI port works with today's firmware, which
  never drives GPIO46.
- **D2, USB's diode, sits by J1** on the right; D1, the edge supply's, stays top left.
- **The HSTX lines are routed by hand** (`preroute.py`), on the bottom layer:
  from the chip's bottom-row fan vias straight down, east together under U1
  (0.2 mm tracks at 0.4 mm pitch, each pair side by side), north short of the
  resistors and up a via beside each one. Left to Freerouting they fanned
  diagonally across the bus lines leaving the chip's east side, and three runs
  of three attempts each left one to four bus nets open. Each line is 57.3-58.0 mm, and
  each pair matches within 0.2 mm.
- **R41-R48 are stacked D2+ at the top,** U40's and J2's order, so neither
  side of them needs a crossing.
- **The TMDS side is routed by hand too:** each line drops to the bottom layer
  beside its resistor, runs under U40, comes up beside its clamp pin (two
  staggered via columns), touches the pad and runs straight into J2. U40 sits
  level with J2 (y 20.1) so that last stretch jogs 0.43 mm at most. J2's four
  shield pins get ground vias behind the pad row, under the connector body;
  U40's GND pins 14 and 19 and VCCA pin 24 get their vias too.
- **HDMI lengths,** pin to pin: 76.4-78.8 mm, two vias each way. Each pair
  matches within 1.5 mm (about 10 ps, a quarter of a percent of a bit at
  252 Mbit/s): CK 0.9, D0 0.9, D1 1.5, D2 0.5 mm.

### The ERC warning

`U4 pin 18 (tri-state) and U3 pin 10 (power input)`: U4's spare channel has its
input tied to ground. That is the intent.

## Next

1. **Check the HDMI-019S footprint against SOFNG's drawing.** It is converted from
   EasyEDA's; the front face is assumed to be 8.02 mm from the pad origin.
2. **Check the TPD12S016's TMDS pin order** (15-23) against TI's drawing. TI's
   text lists them as one group; the order here is EasyEDA's. The clamps are
   symmetric, so a mistake only costs routing.
3. **Check the RP2354B's QSPI pins** for a second device on CS1 in the RP2354
   datasheet.
4. **The TPD12S016 is not recommended for new designs** at TI. Its successors,
   the TPD12S520 and TPD12S521 (TSSOP-38), had 193 and 474 in stock at JLCPCB on
   2026-12-21, against 4,387 for the TPD12S016.

## Routing

```bash
cd hardware
PY=/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3
$PY scripts/flow.py                                   # jar from $FREEROUTING_JAR (or --jar); needs Homebrew's openjdk
scripts/check.sh                                      # ERC errors and DRC; the expected ERC warning passes
python3 scripts/gen_fab.py
```

`flow.py` regenerates the placement and discards all routing, then pre-routes,
autoroutes, finishes and places silkscreen, up to three attempts; Freerouting
does not give the same result twice.

## Regenerating

```bash
cd hardware
python3 scripts/gen_symbols.py                       # project symbols, HDMI footprint
for s in interface mcu video power; do python3 scripts/gen_$s.py; done
PY=/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3
$PY scripts/gen_layout.py                            # skeleton, netlist, placement, planes (discards routing)
$PY scripts/preroute.py                              # the core's and the HDMI lines' locked pre-routes
```

Regenerating a sheet overwrites hand edits; once a sheet is edited in KiCad,
retire its generator. The same goes for `gen_layout.py` once routing starts by
hand.

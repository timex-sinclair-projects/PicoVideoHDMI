# PicoVideo HDMI KiCad project

**A first design, 21 December 2026: not reviewed, not ordered.** It follows
[the board proposal](../docs/board-proposal.md): an RP2354B with 8 MB of QSPI
PSRAM, a buffered 2068 bus, HDMI and USB-C on the right edge, on the TS-Pico v3
and Megabank card. It is built with the Megabank's script pipeline
(TS-2068-Megabank, revision 2, `hardware/scripts/`), itself v3's, copied here and
renamed `pvhdmi`.

**Routed:** all 119 nets with two or more pads, DRC clean (0 violations, 0 unconnected), ERC clean but
for one expected warning (below). 1,214 tracks and 275 vias: 2.18 m of top
copper, 1.52 m of bottom; In1 is solid ground and In2 solid +3V3. Freerouting
closed it on the first attempt, in under 4 minutes, with the HDMI lines,
the USB pair and the bus strobes pre-routed. Every BOM line has an LCSC number (`fab/jlcpcb/`).

![Top](renders/top.png)

![Bottom, seen from underneath](renders/bottom.png)

![The back, with its silkscreen](renders/back-3d.png)

![The front, with its silkscreen](renders/front-3d.png)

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
| `video.kicad_sch` | `gen_video.py` | J2 HDMI-019S; R41-R48 270 R in series with the HSTX pins; U40 TPD12S521 (flow-through TMDS ESD, DDC and HPD level shift, connector 5 V), its pull-ups R52-R57, LV feed R49 and C41-C43, C45; U41 24C32 settings EEPROM with R50/R51 |
| `power.kicad_sch` | `gen_power.py` | +5V diode-OR (edge, USB), TLV1117LV33 for +3V3 |

`gen_symbols.py` writes `lib/pvhdmi.kicad_sym` (the edge connector, v3's, and the
TPD12S521) and the HDMI receptacle's footprint,
`lib/pvhdmi.pretty/HDMI_A_SOFNG_HDMI-019S`, from SOFNG's recommended PCB layout
(the HDMI-019S datasheet, page 2; checked 2026-12-21): 19 pads 0.30 x 2.60 mm at
0.5 mm pitch, centered 0.76 mm behind the rear shell slots; plated slots 0.9 x 2.7 mm
(rear) and 0.9 x 1.70 mm (front), 14.50 mm across and 6.0 mm front to back; the
front slots 4.55 mm from the connector edge, which is on the board edge. EasyEDA's
footprint, the first version, had 0.25 x 1.6 mm pads 0.11 mm too far back, 2.1 mm
front slots and its edge 0.02 mm out.
U40 is a TI TPD12S521 (TSSOP-38, 0.5 mm pitch), chosen over the TPD12S016 the first
version used, which TI marks not recommended for new designs. Its symbol's pins follow
TI's pinout (SLVS639F, section 6, checked 2026-12-21) and sit where they are on the
package: 1-19 down the west side, 38-20 down the east. Each TMDS line has a pin on
each side (D2+ 4 and 35, D2- 6 and 33, D1+ 7/32, D1- 9/30, D0+ 10/29, D0- 12/27,
CK+ 13/26, CK- 15/24), which TI says "must be connected together inline on the PCB".
The external parts are TI's figure 2: 47 k DDC and 100 k HPD pull-ups to 3.3 V on
the RP2354B side, 1k8 DDC pull-ups to 5 V (1.7 k in the figure) and a 10 k HPD
pull-down on the connector side, LV_SUPPLY fed through 10 k, and 100 nF on
5V_SUPPLY, LV_SUPPLY, 5V_OUT and ESD_BYP. CEC is not used and left open.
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
| 46 | - | spare (the TPD12S521 has no enable) |
| 47 | PSRAM_CS | QMI CS1n, R29 pull-up |

### Decisions taken here

- **The core stays where v3 and the Megabank put it** (U20 at (62, 26), 90°), so
  their crystal, DVDD and fan-out pre-routes carry over unchanged. The first
  proposal moved the chip towards the HDMI receptacle; that would have meant redoing
  those pre-routes. The cost is longer HSTX lines, about 55 mm. At 640 x 480 the
  TMDS bit rate is 252 Mbit/s, so that length is not a problem in itself; they
  are routed by hand (below).
- **U21, the PSRAM, takes the Megabank's flash position** by the chip's QSPI pins.
  The RP2354B's own flash is on QSPI CS0 inside the package; U21 shares the QSPI
  pins on CS1 (GPIO47), as v3's optional U22 does.
  Checked 2026-12-21: Raspberry Pi's *Hardware design with RP2350* (section 3.2)
  puts a second memory on an RP2354 on the same QSPI pins, its chip select on a
  GPIO that carries XIP_CS1n, with a pull-up (the GPIO is pulled low at power-up:
  R29 here); QSPI_SS stays with the internal flash and BOOTSEL (section 3.1: R21,
  SW4 through R23). pico-sdk's `io_bank0.h` gives XIP_SS_N[1] as function 9 on
  GPIO 0, 8, 19 and 47 only.
- **U3 is turned round:** its A side is the board's and its B side the bus's, so
  DIR high (`ANS`) drives the bus. U5 enables it whenever /RD is high (bus to
  board, so write data is on the GPIOs before /WR falls) and while `ANS` is high.
- **No HDMI enable:** the TPD12S521's level shifters and 55 mA 5 V output are always
  on, as the first version's were by default. GPIO46 is spare.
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
- **The TMDS side is routed by hand too,** all on the top layer with no vias. U40
  sits against J2 with its TMDS and ground rows level with J2's (both are 0.5 mm
  pitch, in the same order), so each line fans in from its resistor and then runs
  straight under U40, through both its pins, into J2. The ground rows between the
  pairs run on to J2's shield pins, with ground vias behind the pad row, under the
  connector body.
- **HDMI lengths,** chip to connector: 75.0-76.3 mm, two vias each. The pairs match
  within 0.5 mm (D2 0.44, the others 0.05), about 3 ps.
- **HDMI impedance,** calculated 2026-12-21 with a 2D field solver for JLC04161H-7628
  (0.2104 mm prepreg, Dk 4.4, solder mask included): the HSTX bundle is 100-101 ohms a
  pair, the fan from the resistors up to 130, and U40 to J2 122-123, where a ground track
  runs between the two lines of each pair. The last two are 18 mm, 0.1 ns, against a 4 ns
  bit, so they are left as they are. Order that stack-up.
- **DDC and HPD cross under the TMDS lines** by hand, on the bottom layer west of U40:
  U40 has those pins below its TMDS rows, and the chip sends them along the top.
- **The bus strobes and /CLK are routed by hand** from the chip's top row to U4, on
  the top layer with no vias. The two pin rows are in opposite orders, so the lines
  nest: up, east above C27 and C47, south past the crystal. Left to Freerouting,
  two to four of them stayed open in each attempt. Spare GPIO39 is among them and ends on TP4,
  above U4.

- **The USB pair is routed by hand,** side by side from R26/R27 to J1: 88.9 and
  93.2 mm, two vias each. It runs on the bottom layer under the chip and the strobes,
  1.6 mm clear of the HSTX bundle, and crosses that bundle's northward run on the top
  layer. J1's CC resistors, R24 and R25, each sit level with their own pin so the pair
  passes between them.
- **No vias on the tongue:** a rule area keeps them off it, since the 2068's contacts
  slide over it. Freerouting once put one between two fingers, which DRC passed.
- **Silkscreen** (`silk.py`): the front has labels for the connectors, buttons and test
  pads, pin 1 marks, the diodes' outlines and the end fingers' numbers. Reference
  designators are on F.Fab only. The back has the PicoVideo "Hi-Def Monitor
  Interface" badge and the Timex Sinclair logo (`art/`); their light parts are ink,
  so they need a dark mask.

### The ERC warning

`U4 pin 18 (tri-state) and U3 pin 10 (power input)`: U4's spare channel has its
input tied to ground. That is the intent.

## Next

1. **U40's stock is thin:** 474 TPD12S521DBTR at JLCPCB on 2026-12-21. Re-check at
   order time. The TPD12S016 design (TSSOP-24, 4,387 in stock, but not recommended
   for new designs) is in the git history if it runs out.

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

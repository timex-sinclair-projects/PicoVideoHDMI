# Proposal: a PicoVideo HDMI board of its own

**Status: designed (21 December 2026), not reviewed or ordered.** The KiCad project is in
[`hardware/`](../hardware/README.md), and this document now matches it; where the design
departed from the first proposal, the text says so. The firmware changes below are still
to be done. The proposal follows a discussion with
David about joining this project to the TS-2068 Megabank. The answer was to keep two
boards. This one gets its own memory and its own PCB, and the Megabank stays a plain
memory card. The parts were checked against JLCPCB's catalog on 2026-12-21.

**Decided since (21 December):** the board buffers the bus as the rest of the family
does, it shares the TS-Pico v3 and Megabank card footprint, and its HDMI and USB-C
connectors both go on the right edge.

## Why a board of its own

The firmware here runs on the OpenSpand card, which was made for other work. It does
the job, and it passed the board test on a TS2068. A card made for video would add
four things:

- **Memory for pictures.** Mode 9's two pages already take 192 KB of the RP2350's
  520 KB. More pages, tiles, sprites, fonts and decoded images need more room than
  that. Jon's experiments and higher-end video features need it too.
- **HDMI and USB where cables can reach them**, both on the right edge of the card.
- **A buffered bus**, like the TS-Pico and the Megabank, so the RP2354B never sees
  the 2068's 5 V.
- **Parts chosen for JLCPCB assembly**, all in stock.

**Why not share the Megabank's RAM.** The first idea was one board, with the video
RP2350 reading the Megabank's memory directly. That needs bus switches and a
handshake, plus a time slot between Z80 cycles for every video read, which comes to
about 0.8 MB/s while the Z80 runs. The video side never needs to write to the Z80's
memory, so it can keep its own. Separate boards also let each one sell on its own.
Fewer people are expected to want the memory card than this one.

## The design in short

| | |
|---|---|
| Controller | **RP2354B**: an RP2350B with 2 MB of flash inside, so there is no flash chip |
| Memory | **8 MB QSPI PSRAM** on the RP2350's second QSPI chip select (QMI CS1), mapped into the address space for reads and writes |
| Video out | HSTX, 8 pins, into a **right-angle HDMI receptacle on the right edge**, with an ESD/DDC/HPD protection chip |
| Bus | Through four 74LVC245 buffers, as on the Megabank. Watched as now: every Z80 write, plus the answers to `IN` from PicoVideo's ports |
| Board | The TS-Pico v3 and Megabank card: 130 × 56 mm with the gold-finger tongue, four layers. HDMI and USB-C on the right edge |
| Settings | An I²C EEPROM, as on the OpenSpand card (gamma and normal-color levels) |
| Firmware | This project's, with the PSRAM added. Everything that works today keeps working |

## Memory: 8 MB QSPI PSRAM

**APS6404L-3SQR-SN** (AP Memory, 64 Mbit, SOP-8), with the **LY68L6400SLIT** (Lyontek)
as a pin-compatible alternate. This is the memory the Pimoroni Pico Plus 2 and other
RP2350 boards use with QMI CS1. On the RP2350B, CS1 can go to GPIO 0, 8, 19 or 47. The
first three are taken here (D0, A0 and the last HSTX pin), so CS1 goes to **GPIO47**.

**What it is for:**
- Mode 9's pages move out of the RP2350's own SRAM, and there can be many more of them:
  8 MB holds about 85 pages of 96 KB, so the gain is animation and double buffering
  across many pages.
- Room for new modes and for what Jon wants to try: tile maps, sprites, fonts, images
  decoded in advance.
- The firmware's own large tables, which free on-chip RAM for line buffers.

**How the Z80 fills it.** Mode 9's two routes already exist, so they grow rather than
anything new being added:
- **Ports E0h–E3h.** The address register is 18 bits today (E1h, E2h, E3h bits 0–1).
  E3h's spare bits carry it to 23 bits, which covers 8 MB. A program written for today's
  card writes 0–3 to E3h, so it lands in the same place.
  **The wrap stays as it is.** Today the address wraps at the end of a 96 KB page,
  and it is checked against the page only when E3h is written (issue #1). Within
  today's two pages that must not change: a program that runs off the end of page 1
  still wraps, rather than running on into page 2. Only addresses that E3h's new bits
  select reach the rest of the PSRAM, and each page there wraps the same way.
- **The memory window** (`$52`/`$53`). Memory writes to a chosen 16 KB of the 2068's
  address space are copied into a chosen part of a page. A new register picks which
  8 KB or 16 KB of the PSRAM a window writes into.

**Speed.** The QMI runs the PSRAM in quad mode at up to 133 MHz, or a divided-down
system clock. That is tens of MB/s when reading through the cache or by DMA, against
the 5.9 MB/s mode 9 needs (512 bytes × 192 lines × 60 Hz), or 7.4 MB/s as an upper
bound if a future mode fills all 240 lines. **Measure it on the first
board** before planning modes around it.

**Two rules for the firmware:**
- **Core 1 never touches the PSRAM.** It runs the bus with interrupts off, and a PSRAM
  access that waits behind a cache refill or a DMA could make it miss a Z80 write.
  Writes bound for the PSRAM go into a ring in on-chip SRAM, as the beeper and AY
  queues do. Core 0, or a DMA channel, drains the ring.
- **The line about to be shown is fetched ahead, by DMA, into on-chip SRAM**, as the
  render path already works 24 lines ahead. Scan-out never reads the PSRAM directly.

**Not battery-backed, on purpose.** Like the Megabank's revision 2, it starts empty at
power-on. A program loads what it needs.

## HDMI on the right edge

A right-angle type-A receptacle is about 15 mm wide and opens to the right. The eight
HSTX pins are **GPIO12–19**, as today. Each line gets a 270 Ω series resistor, as on
many RP2350 DVI boards (open question 1; check what the OpenSpand card fits).

The first proposal kept the pairs short and on one layer. In the design they are
75–76 mm from chip to connector, because the RP2354B stays where the family has it (see
Board, below): about 58 mm on the bottom layer to the resistors, then 18 mm on the top
layer, with two vias a line. The two lines of each pair run side by side and match
within 0.5 mm. The tracks are 0.2 mm wide and 0.2 mm apart. On
JLCPCB's JLC04161H-7628 stack-up (0.2104 mm from the outer copper to the planes) that
calculates to 100–101 Ω a pair on the bottom layer. The top layer's 18 mm is higher: up to
130 Ω where the lines fan in from the resistors, and 122–123 Ω from the TPD12S521 to the
connector, whose pin order puts a ground track between the two lines of each pair. A
simulation at 252 Mbit/s a line shows no meaningful difference from a uniform 100 Ω, so
neither needs changing. It assumed the chip's drive strength and the stray capacitances,
and left out the vias and cable loss, so the first board still has to be tried on real
displays (open question 1).

A **TPD12S521** sits between the RP2350 and the connector. It protects the four pairs
from ESD (each line runs straight through it, in the connector's pin order) and feeds
the connector's 5 V, which is always on: the chip has no enable pin. It also shifts DDC (the display's I²C, for EDID) and HPD (hot-plug
detect) between 5 V and 3.3 V. (The first design used the TPD12S016, which TI marks
not recommended for new designs.) With it, the firmware can:
- read HPD, and only start HDMI when a display is attached, as it already follows
  the 2068's power;
- read the display's EDID later, to pick a mode the display prefers. Today the mode is
  fixed at 640 × 480, which every HDMI display accepts.

## Bus buffers

Four **74LVC245APW** (TSSOP-20, LCSC C6082) at 3.3 V, the part and the layout the
Megabank uses. LVC inputs take 5 V, and their Ioff feature keeps them off the bus
while the board is unpowered, so the RP2354B sees only 3.3 V signals at all times,
including the moment at power-on before its own supply is up.

| Buffer | Carries | DIR | /OE |
|---|---|---|---|
| U1 | A0–A7, bus to board | tied (bus to board) | tied low, always on |
| U2 | A8–A15, bus to board | tied (bus to board) | tied low, always on |
| U3 | D0–D7, both ways | the `ANS` GPIO | a NOR gate, U5: `NOR(nRD_L, ANS)` |
| U4 | /MREQ, /IORQ, /RD, /WR, /RESET, /M1, the Z80 clock, one spare (tied off) | tied (bus to board) | tied low, always on |

**The data buffer.** The card mostly listens, and it answers only an `IN` from its
own ports, so U3 is set up for that:
- U3's A side faces the board and its B side the bus, so DIR high drives the bus.
  DIR comes from one GPIO, `ANS`, which a 10 kΩ pull-down holds low (bus to board)
  through reset and whenever the chip is unpowered.
- /OE comes from a **74LVC1G02GW** NOR gate (C353856) fed by the buffered /RD (`nRD_L`) and `ANS`.
  Whenever /RD is high the buffer is on, bus to board, so the data of every write is
  already on the GPIOs before /WR falls, as it is on today's card. While the Z80
  reads from anything else, /RD is low and `ANS` is low, so the buffer is off and
  the card stays off the bus.
- To answer an `IN`, core 1 puts the byte on GPIO0–7 and turns them to outputs as
  today, then raises `ANS`: DIR turns to board-to-bus and the NOR turns the buffer
  on. When /RD goes high it turns GPIO0–7 back to inputs, then drops `ANS`.
- With `ANS` low the buffer can never drive the bus, so a crashed or unprogrammed
  RP2354B leaves the 2068 alone.

**The clock goes through U4** with the strobes. LVC parts pass 3.5 MHz with a few
nanoseconds' delay, so `host_clock_running()` sees it as it does now. Neither the
TS-Pico nor the Megabank buffers a clock, so check the edge on the first board.

Each buffer adds about 4–6 ns. The Z80 gives an `IN` answer hundreds of nanoseconds
before it samples it, and the write data is buffered continuously, so neither is
tight. The card drives nothing else on the bus: no /WAIT, /INT, /NMI or /BE.

## GPIO budget

| GPIO | Use | Count |
|---|---|---|
| 0–7 | D0–D7 | 8 |
| 8–11, 20–31 | A0–A3, A15–A4 (as today, reversed) | 16 |
| 12–19 | HSTX: three TMDS pairs and the clock | 8 |
| 32 | `ANS`: answer an `IN` (U3's DIR and, through the NOR, its enable) | 1 |
| 33–38 | /MREQ, /IORQ, /RD, /WR, /RESET, /M1 | 6 |
| 39 | free, on test pad TP4 | 0 |
| 40 | the Z80 clock (the 2068's power detect), through U4 | 1 |
| 41 | HPD, from the TPD12S521 | 1 |
| 42, 43 | I²C1: the settings EEPROM | 2 |
| 44, 45 | DDC (I²C0 SDA/SCL on these pins), through the TPD12S521 | 2 |
| 46 | free (the TPD12S521 has no enable) | 0 |
| 47 | PSRAM chip select (QMI CS1) | 1 |
| **Used** | | **46 of 48** |

The bus pins and HSTX are the OpenSpand card's, so the firmware moves over with only
new pin definitions and `ANS`. The buffers settle the 5 V question: every GPIO,
GPIO40–47 included, now sees only 3.3 V, so the Z80 clock can stay on GPIO40 (an ADC
pin, which would not take 5 V) and `host_clock_running()` needs no change. GPIO39 and
GPIO46 are spare. GPIO39 comes out on a test pad, TP4, and could take /RFSH or /INT through
U4's spare slot on a later revision.

## Parts (JLCPCB, 2026-12-21)

| Function | Part | LCSC | Stock | Unit price |
|---|---|---|---|---|
| Controller | **RP2354B** (QFN-80, 2 MB flash inside) | C39843328 | 4,718 | $1.51 |
| PSRAM, 8 MB QSPI | **APS6404L-3SQR-SN** (SOP-8) | C5333729 | 1,346 | $3.92 |
| PSRAM, alternate | LY68L6400SLIT (same pinout) | C261881 | 553 | $1.86 |
| Core supply, 1.2 V | ME6211C12M5G-N (SOT-23-5), as on the Megabank and OpenSpand | C236672 | 23,825 | $0.06 |
| Crystal, 12 MHz | Abracon ABM8-272-T3 (10 pF load, with 15 pF capacitors), as on v3 and the Megabank | C20625731 | 7,121 | $0.39 |
| HDMI receptacle, right angle | SOFNG HDMI-019S; or BOOMELE HDMI-001 (C138388, 8,737 in stock, $0.24), which would need its own footprint | C111617 | 9,416 | $0.26 |
| HDMI ESD, DDC/HPD shift, connector 5 V | TPD12S521DBTR (TSSOP-38) | C126920 | 474 | $1.00 |
| ESD, alternate (no level shift; not laid out) | 2 × RClamp0524P | C40960 | 115,269 | $0.06 |
| Bus buffers | 4 × 74LVC245APW,118 (TSSOP-20), as on the Megabank | C6082 | 155,406 | $0.19 |
| NOR gate, data-buffer enable | Nexperia 74LVC1G02GW,125 (TSSOP-5, the SOT-353 footprint), the same maker as the buffers | C353856 | 6,810 | $0.08 |
| USB-C receptacle | HRO TYPE-C-31-M-12, as on the Megabank and v3 | C165948 | 205,785 | $0.19 |
| 5 V diode-OR (edge and USB) | 2 × SS34 (basic part, no loading fee) | C8678 | 3,672,014 | $0.03 |
| 3.3 V regulator | TLV1117LV33DCYR (SOT-223), as on the Megabank | C15578 | 9,860 | $0.40 |
| HSTX series resistors | 8 × 270 Ω, 0603, UNI-ROYAL 0603WAF2700T5E (basic) | C22966 | 625,704 | $0.0016 |
| Settings EEPROM | 24C32, I²C, as on the OpenSpand card: Microchip AT24C32D-SSHM-T (SOIC-8, 1.7–5.5 V) | C60583 | 31,541 | $0.32 |

All but the SS34s and the resistors are extended parts, at a $3 loading
fee each. Every LCSC number, stock count and single-unit price was checked on
JLCPCB's parts pages on 2026-12-21. The table covers the main parts; the full list, with
the small passives and buttons, is `hardware/bom/`. The TPD12S521's stock is thin, so
check it again when ordering. The EEPROM is a pick, not the OpenSpand card's
own part, which was not checked; any 24C32 at the same I²C address works. The
power sheet (USB-C, the SS34 diode-OR of edge 5 V and
VBUS, the TLV1117 and the ME6211 for DVDD) is copied from the Megabank's.

## Board

- **Form factor: the TS-Pico v3 and Megabank card.** 130 × 56 mm body, plus the
  83.66 × 8.25 mm tongue (64.25 mm overall) with the `TS2068_EdgeConnector_2x32`
  fingers for the expansion-bus extender, and M3 holes at (5, 5), (113.6, 4.2),
  (5, 51) and (112, 51.5), so it shares the extender, brackets and standoffs. "Right"
  is as the family uses it: seen from the top, fingers at the bottom, position 1 on
  the left.
- **HDMI and USB-C on the right edge,** both opening to the right, between the two
  right-hand holes: HDMI at y 14–30 mm, USB-C below it at y 39–49 mm. The right edge is clear of the tongue, which ends at x = 102 mm.
  On the Megabank and v3 the USB-C is on the left edge; here it moves so both cables
  leave the same side. Check each connector's depth against the screw heads at
  x = 112–113.6 mm.
- **The RP2354B stays where v3 and the Megabank have it** (U20 at (62, 26)), so their
  crystal, DVDD and fan-out pre-routes carry over unchanged. The first proposal moved it
  to the right half, near the HDMI receptacle, to keep the HSTX pairs short. That would
  have meant redoing those pre-routes; the cost of staying is the longer pairs described
  under HDMI.
- **The PSRAM takes the Megabank's flash position,** by the chip's QSPI pins.
- **The buffers along the tongue,** between the fingers and the RP2354B, as on the
  Megabank: U3, U2 and U4 in a row over the fingers, with U1 above U2.
- **Four layers,** with ground and 3.3 V inside, as on the Megabank. The top layer's part
  of the HDMI pairs runs over the ground plane, and the bottom layer's over the 3.3 V
  plane.
- **No vias on the tongue,** where the connector's contacts slide.
- **The generator pipeline** from the Megabank's `hardware/scripts` (schematic from
  Python, placement table, pre-routes, Freerouting, JLCPCB files), with the
  RP2350B core circuit and its pre-routes copied as the Megabank copied v3's.

## Firmware changes

1. Pin definitions for the new board (the bus, HSTX and clock pins stay the same as
   the OpenSpand card's), plus `ANS` on GPIO32.
2. In `ioRead()`, raise `ANS` after turning GPIO0–7 to outputs, and drop it after
   turning them back to inputs. `ANS` is set low at start-up and by `busReset()`.
3. Set up the PSRAM on QMI CS1 at start-up, with a quick size and pattern test shown on
   the status line.
4. Move mode 9's pages into the PSRAM, with DMA prefetch into line buffers. Re-measure
   the worst line time, which is 13.0 µs today.
5. Widen the E0h–E3h address to 23 bits, and add a window register for the PSRAM.
6. HPD: start HDMI only with a display attached, alongside the 2068-power check.
7. Later: EDID, and modes that use the extra memory.

Programs written for PicoVideo 4.6 and for today's card keep working. Nothing in the
compatibility list changes.

## Open questions

1. **HSTX resistors:** 270 Ω is the DVI-board habit. An HDMI analyzer, or at least a
   long cable and several displays, should confirm the eye before boards are ordered.
2. **The Megabank's banks:** the card already ignores screen writes to chunks a
   Megabank bank owns. It could also copy Z80 writes to banks into the PSRAM, keeping
   a mirror of up to 4 MB of the Megabank. That would let a program pass large images
   to the video side at `LDIR` speed. It is not needed now. It would only take
   firmware, so it can wait.
3. **A quick prototype first:** a Pico 2 with a PSRAM (or a Pimoroni Pico Plus 2) and
   an HSTX-to-HDMI adapter, wired to the bus, would test the PSRAM rules above before
   any PCB.

# Proposal: a PicoVideo HDMI board of its own

**Status: proposal (21 December 2026), not decided.** It follows a discussion with
David about joining this project to the TS-2068 Megabank. The answer was to keep two
boards. This one gets its own memory and its own PCB, and the Megabank stays a plain
memory card. The parts were checked against JLCPCB's catalog on 2026-12-21.

## Why a board of its own

The firmware here runs on the OpenSpand card, which was made for other work. It does
the job, and it passed the board test on a TS2068. A card made for video would add
three things:

- **Memory for pictures.** Mode 9's two pages already take 192 KB of the RP2350's
  520 KB. More pages, tiles, sprites, fonts and decoded images need more room than
  that. Jon's experiments and higher-end video features need it too.
- **HDMI where a cable can reach it**, on the right edge of the card.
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
| Bus | Watched as now: every Z80 write, plus the answers to `IN` from PicoVideo's ports |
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
many RP2350 DVI boards (open question 3; check what the OpenSpand card fits). Each pair goes to the
connector as a 100 Ω differential pair, kept short on one layer over a solid ground
plane.

A **TPD12S016** sits between the RP2350 and the connector. It protects the four pairs
from ESD and switches the connector's 5 V. It also shifts DDC (the display's I²C, for
EDID) and HPD (hot-plug detect) between 5 V and 3.3 V. With it, the firmware can:
- read HPD, and only start HDMI when a display is attached, as it already follows
  the 2068's power;
- read the display's EDID later, to pick a mode the display prefers. Today the mode is
  fixed at 640 × 480, which every HDMI display accepts.

## GPIO budget

| GPIO | Use | Count |
|---|---|---|
| 0–7 | D0–D7 | 8 |
| 8–11, 20–31 | A0–A3, A15–A4 (as today, reversed) | 16 |
| 12–19 | HSTX: three TMDS pairs and the clock | 8 |
| 32 | free | 1 |
| 33–38 | /MREQ, /IORQ, /RD, /WR, /RESET, /M1 | 6 |
| 39 | the Z80 clock (the 2068's power detect), moved from GPIO40 | 1 |
| 40 | free (an ADC pin: 3.3 V signals only) | 1 |
| 41 | HPD, from the TPD12S016 | 1 |
| 42, 43 | I²C1: the settings EEPROM | 2 |
| 44, 45 | DDC (I²C0 SDA/SCL on these pins), through the TPD12S016 | 2 |
| 46 | the TPD12S016's enables, CT_HPD and LS_OE tied together (connector 5 V and level shifters) | 1 |
| 47 | PSRAM chip select (QMI CS1) | 1 |
| **Used** | | **46 of 48** |

The bus pins and HSTX are the OpenSpand card's, so the firmware moves over with only
new pin definitions. **The one move is the Z80 clock, from GPIO40 to GPIO39.** On the
RP2350B, GPIO40–47 are the ADC pins, and they are not 5 V tolerant, so the 2068's
5 V clock must not reach them. GPIO39 is the highest 5 V-tolerant pin, so the clock
goes there; the firmware's `host_clock_running()` reads bit 7 of `gpio_hi_in`
instead of bit 8. (If the OpenSpand card wires the clock straight to GPIO40, it runs
that pin out of spec today; check its schematic.) Everything on GPIO40–47 is now a
3.3 V signal. GPIO32 and GPIO40 are spare, for test pads or a data-buffer enable
(open question 2); only GPIO32 may take a 5 V signal.

## Parts (JLCPCB, 2026-12-21)

| Function | Part | LCSC | Stock | Unit price |
|---|---|---|---|---|
| Controller | **RP2354B** (QFN-80, 2 MB flash inside) | C39843328 | 4,718 | $1.51 |
| PSRAM, 8 MB QSPI | **APS6404L-3SQR-SN** (SOP-8) | C5333729 | 1,360 | $3.92 |
| PSRAM, alternate | LY68L6400SLIT (same pinout) | C261881 | 553 | $1.86 |
| Core supply, 1.2 V | ME6211C12M5G-N (SOT-23-5), as on the Megabank and OpenSpand | C236672 | 23,816 | $0.06 |
| Crystal, 12 MHz | X322512MSB4SI (basic part, no loading fee) | C9002 | 389,035 | $0.09 |
| HDMI receptacle, right angle | HDMI-019S; or BOOMELE HDMI-001 (C138388, 8,737 in stock) | C111617 | 9,416 | $0.26 |
| HDMI ESD, DDC/HPD shift, 5 V switch | TPD12S016PWR (TSSOP-24) | C201665 | 4,387 | $0.87 |
| ESD, alternate (no level shift) | 2 × RClamp0524P | C40960 | 119,805 | $0.06 |
| AND gate, data-bus enable for `IN` answers | 74LVC1G08GV (only with buffers, open question 2) | C19829591 | 14,685 | $0.06 |
| HSTX series resistors | 8 × 270 Ω, 0603 (basic) | | | |
| Settings EEPROM | 24C32, I²C, as on the OpenSpand card | | | |

All but the crystal and the resistors are extended parts, at a $3 loading fee each.
The 3.3 V regulator, USB-C, the 5 V diode-OR (bus and USB) and the passives can follow
the Megabank's power sheet, which is built the same way.

## Board

- **Form factor:** the Megabank's and TS-Pico v3's card (130 × 56 mm, gold fingers,
  for the expansion-bus extender), or the OpenSpand card's ZX81 edge on the 2068's
  rear connector (open question 1). The extender card is preferred, since it matches
  the rest of the family and can sit beside the TS-Pico and a Megabank.
- **HDMI on the right edge.** The RP2354B goes near it, so the four HSTX pairs are a
  few centimetres long and on one layer.
- **Four layers,** with ground and 3.3 V inside, as on the Megabank: the HDMI pairs
  need the solid ground under them.
- **The generator pipeline** from the Megabank's `hardware/scripts` (schematic from
  Python, placement table, pre-routes, Freerouting, JLCPCB files), with the
  RP2350B core circuit and its pre-routes copied as the Megabank copied v3's.

## Firmware changes

1. Pin definitions for the new board (most stay the same as the OpenSpand card's;
   the Z80 clock moves from GPIO40 to GPIO39).
2. Set up the PSRAM on QMI CS1 at start-up, with a quick size and pattern test shown on
   the status line.
3. Move mode 9's pages into the PSRAM, with DMA prefetch into line buffers. Re-measure
   the worst line time, which is 13.0 µs today.
4. Widen the E0h–E3h address to 23 bits, and add a window register for the PSRAM.
5. HPD: start HDMI only with a display attached, alongside the 2068-power check.
6. Later: EDID, and modes that use the extra memory.

Programs written for PicoVideo 4.6 and for today's card keep working. Nothing in the
compatibility list changes.

## Open questions

1. **Form factor:** the extender card with gold fingers, or the rear connector like
   the OpenSpand card?
2. **Bus buffers or not.** The OpenSpand card reads the 5 V bus directly, because
   GPIO0–39 are 5 V tolerant while the chip is powered. It works, but only while the
   RP2354B's 3.3 V supply is up. At power-on the 2068's bus signals reach 5 V before
   the board's regulator has brought 3.3 V up, and for that moment the pins see 5 V
   with the chip unpowered, which is outside the data sheet. 74LVC245 buffers (as on the Megabank) would cost about
   $0.40 and two pins (an enable and the `IN` answer's direction), and would protect
   the RP2354B. The firmware would need no change.
3. **HSTX resistors:** 270 Ω is the DVI-board habit. An HDMI analyser, or at least a
   long cable and several displays, should confirm the eye before boards are ordered.
4. **The Megabank's banks:** the card already ignores screen writes to chunks a
   Megabank bank owns. It could also copy Z80 writes to banks into the PSRAM, keeping
   a mirror of up to 4 MB of the Megabank. That would let a program pass large images
   to the video side at `LDIR` speed. It is not needed now. It would only take
   firmware, so it can wait.
5. **A quick prototype first:** a Pico 2 with a PSRAM (or a Pimoroni Pico Plus 2) and
   an HSTX-to-HDMI adapter, wired to the bus, would test the PSRAM rules above before
   any PCB.

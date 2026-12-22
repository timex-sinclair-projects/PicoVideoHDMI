#!/usr/bin/env python3
"""Generate interface.kicad_sch: the 2068 side of the PicoVideo HDMI card.

Contents (docs/board-proposal.md, "Bus buffers"):
  P1   TS2068 edge connector (v3's gold fingers)
  U1   74LVC245  Z80 A0-A7  -> BA0-BA7     always on (fixed B->A)
  U2   74LVC245  Z80 A8-A15 -> BA8-BA15    always on
  U3   74LVC245  SD0-SD7 (A, board) <-> D0-D7 (B, bus): DIR = ANS (high: board -> bus),
                 /OE = nDOE = NOR(nRD_L, ANS). The buffer is on, bus -> board, whenever /RD
                 is high, so write data reaches the GPIOs before /WR falls; it drives the
                 bus only while the firmware holds ANS high to answer an IN.
  U4   74LVC245  Z80 control and clock -> 3.3 V copies (fixed B->A): /MREQ /IORQ /RD /WR
                 /RESET /M1 and the 2068's /CLK; the eighth channel is spare (input grounded)
  U5   74LVC1G02 NOR: nDOE = NOR(nRD_L, ANS)
  R1   ANS pull-down: the data buffer cannot drive the bus until the firmware runs
The card watches the bus and answers IN from PicoVideo's ports. It drives nothing else.
Net naming: n<NAME> = active low; _L = 3.3 V copy of a bus signal.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from schlib import Sheet  # noqa: E402

TSSOP20 = "Package_SO:TSSOP-20_4.4x6.5mm_P0.65mm"
SC70_5 = "Package_TO_SOT_SMD:SOT-353_SC-70-5"
R0603 = "Resistor_SMD:R_0603_1608Metric"
C0603 = "Capacitor_SMD:C_0603_1608Metric"

OUT, IN, BI = "output", "input", "bidirectional"


def main():
    s = Sheet("pvhdmi.kicad_sch", "interface.kicad_sch", "PicoVideo HDMI: 2068 Interface")
    s.text("2068 bus interface. Nets: n = active low, _L = 3.3 V copy of a bus signal, BAn = buffered address, SDn = board-side data.", 20, 285, 2.5)
    s.text("Power: edge +5V (B4) goes to the power sheet as +5V_EDGE. +15V (B3) unused. LVC inputs take the 2068's 5 V and are off the bus when unpowered (Ioff).", 20, 290, 2.0)

    # ---- P1 edge connector -------------------------------------------------
    P1 = s.place("pvhdmi:TS2068_Edge", "P1", "TS2068_Edge", "pvhdmi:TS2068_EdgeConnector_2x32", 60, 120)
    used = {
        "A1": "GND", "B1": "GND", "A32": "GND", "B32": "GND", "B7": "GND", "B8": "GND",
        "A4": "D7", "A7": "D0", "A8": "D1", "A9": "D2", "A10": "D6", "A11": "D5", "A12": "D3", "A13": "D4",
        "A17": "nMREQ", "A18": "nIORQ", "A19": "nRD", "A20": "nWR", "A24": "nRESET", "A25": "nM1",
        "B9": "nCLK",
        "B10": "A0", "B11": "A1", "B12": "A2", "B13": "A3",
        "B14": "A15", "B15": "A14", "B16": "A13", "B17": "A12", "B18": "A11", "B19": "A10", "B20": "A9", "B21": "A8",
        "B22": "A7", "B23": "A6", "B24": "A5", "B25": "A4",
    }
    for pin, net in used.items():
        s.label(net, P1.pin(pin))
    s.glabel("+5V_EDGE", P1.pin("B4"), OUT)
    for side in "AB":
        for pos in range(1, 33):
            pin = f"{side}{pos}"
            if pos != 6 and pin not in used and pin != "B4":
                s.nc(P1.pin(pin))

    s.power("+3V3", 330, 30, "#PWR01", flag=False)
    s.power("GND", 360, 40, "#PWR02", flag=False)

    def transceiver(ref, x, y):
        return s.place("74xx:74LS245", ref, "74LVC245APW", TSSOP20, x, y)

    # ---- U1/U2 address buffers, B (Z80) -> A (3.3 V), always enabled, as on the Megabank ----
    U1 = transceiver("U1", 150, 50)
    for b_, idx in zip(range(7, -1, -1), [0, 1, 2, 3, 7, 6, 5, 4]):
        s.label(f"A{idx}", U1.pin(f"B{b_}"))
        s.glabel(f"BA{idx}", U1.pin(f"A{b_}"), OUT)
    U2 = transceiver("U2", 150, 110)
    for b_, idx in zip(range(7, -1, -1), [15, 14, 13, 12, 11, 10, 9, 8]):
        s.label(f"A{idx}", U2.pin(f"B{b_}"))
        s.glabel(f"BA{idx}", U2.pin(f"A{b_}"), OUT)
    for U in (U1, U2):
        s.label("GND", U.pin("1"))       # DIR low: B -> A
        s.label("GND", U.pin("19"))      # always enabled
        s.label("+3V3", U.pin("20")); s.label("GND", U.pin("10"))

    # ---- U3 data transceiver: A = board (SD), B = Z80 (faces the fingers at 270 degrees) ----
    # Channel k: B side in finger order once the part is turned 180 degrees (D7 D0 D1 D2 D6 D5 D3 D4
    # from the left), so channel k carries D[order[7 - k]]. SDn must stay on GPIOn.
    U3 = transceiver("U3", 150, 170)
    order = [7, 0, 1, 2, 6, 5, 3, 4]
    for k in range(8):
        d = order[7 - k]
        s.label(f"D{d}", U3.pin(f"B{k}"))
        s.glabel(f"SD{d}", U3.pin(f"A{k}"), BI)
    s.glabel("ANS", U3.pin("1"), IN)       # DIR: high = A -> B = board -> bus
    s.label("nDOE", U3.pin("19"))
    s.label("+3V3", U3.pin("20")); s.label("GND", U3.pin("10"))

    # ---- U4 control inputs and the clock, B (Z80) -> A (3.3 V) ---------------------------
    U4 = transceiver("U4", 150, 230)
    ctl = ["nMREQ", "nIORQ", "nRD", "nWR", "nRESET", "nM1", "nCLK", None]
    for b_, src in zip(range(7, -1, -1), ctl):
        if src:
            s.label(src, U4.pin(f"B{b_}"))
            s.glabel(src + "_L", U4.pin(f"A{b_}"), OUT)
        else:
            s.label("GND", U4.pin(f"B{b_}"))
            s.nc(U4.pin(f"A{b_}"))
    s.label("GND", U4.pin("1")); s.label("GND", U4.pin("19"))
    s.label("+3V3", U4.pin("20")); s.label("GND", U4.pin("10"))
    s.text("U4: the strobes and the 2068's /CLK (finger B9; the firmware watches it to follow the 2068's power). Channel 0 spare: input grounded.", 120, 265, 1.5)

    # ---- U5 data buffer enable -----------------------------------------------------------
    U5 = s.place("74xGxx:74LVC1G02", "U5", "74LVC1G02", SC70_5, 260, 60)
    s.glabel("nRD_L", U5.pin("1"), IN); s.glabel("ANS", U5.pin("2"), IN); s.label("nDOE", U5.pin("4"))
    s.label("+3V3", U5.pin("5")); s.label("GND", U5.pin("3"))
    R1 = s.place("Device:R", "R1", "10k", R0603, 290, 60)
    s.glabel("ANS", R1.pin("1"), IN); s.label("GND", R1.pin("2"))
    s.text("U5: nDOE = NOR(nRD_L, ANS). /RD high: buffer on, bus -> board (write data). /RD low: off, unless ANS answers an IN.", 245, 80, 1.5)
    s.text("R1: ANS held low until the firmware runs, so U3 can never drive the bus from a blank or crashed chip.", 245, 83, 1.5)

    # ---- decoupling ------------------------------------------------------------
    for k in range(5):          # C1-C4: U1-U4, C5: U5
        C = s.place("Device:C", f"C{k + 1}", "100n", C0603, 40 + 9 * k, 255)
        s.label("+3V3", C.pin("1")); s.label("GND", C.pin("2"))

    s.write()
    print("wrote interface.kicad_sch")


if __name__ == "__main__":
    main()

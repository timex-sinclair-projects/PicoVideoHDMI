#!/usr/bin/env python3
"""Build the placed (unrouted) board from the schematic netlist.

Copied from the Megabank (itself v3's, tspico-hardware scripts/gen_layout.py) with a new placement table.
Run with KiCad's bundled Python (it has the pcbnew module):
  /Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3 scripts/gen_layout.py

Steps: regenerate the skeleton (outline, edge connector, holes, fiducials) with
gen_board.py, export the netlist with kicad-cli, load every footprint from the
KiCad or project library, assign nets, place parts per P below, add GND (In1.Cu)
and +3V3 (In2.Cu) zones, save pvhdmi.kicad_pcb.

Coordinates: mm, board origin at the top-left corner of the body, y down.
Body 130 x 56 (v3's); tongue below y = 56 between x = 18.48 and 102.14.
Rotation: degrees counter-clockwise as in KiCad.
"""
import os
import re
import subprocess
import sys

import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
HW = os.path.dirname(HERE)
KICAD_FP = "/Applications/KiCad/KiCad.app/Contents/SharedSupport/footprints"
KICAD_CLI = "/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli"
PCB = os.path.join(HW, "pvhdmi.kicad_pcb")
NET = "/tmp/pvhdmi.net"

# ---------------------------------------------------------------------------
# Placement: ref -> (x, y, rot). Anything not listed is parked off-board.
# ---------------------------------------------------------------------------
P = {}


def row(refs, x0, y, dx, rot=0):
    for i, r in enumerate(refs):
        P[r] = (x0 + i * dx, y, rot)


BODY_H = 56.0
R3Y, R2Y = BODY_H - 5.5, BODY_H - 13.5      # transceiver row (over the fingers), second row

# ---- bus interface, as on the Megabank (and v3) -------------------------------------------
# Row 3, nearest the fingers: data U3 over D0-D7, turned to 270 degrees so its B side (the
# Z80's; A is the board's) faces the fingers; high address byte U2 over A15-A8; control U4
# over /MREQ../M1. Row 2: low address byte U1 above U2.
P["U3"], P["C3"] = (40, R3Y, 270), (48, R3Y, 90)
P["U2"], P["C2"] = (63, R3Y, 270), (69, R3Y, 90)
P["U4"], P["C4"] = (80, R3Y, 270), (86, R3Y, 90)
P["U1"], P["C1"] = (63, R2Y, 270), (68.4, R2Y, 90)
# the data buffer's enable (NOR) and ANS's pull-down, between C3 and U2 where the Megabank
# has its /INT and /NMI parts
P["U5"], P["C5"] = (51.5, 48.0, 0), (51.5, 51.5, 0)
P["R1"] = (56.5, 48.0, 0)

# ---- RP2354B core: the Megabank's placement, so preroute.py's crystal and fan-out carry over ---
# Rotated so GPIO0-7 (the SD bus) sit at the bottom-left corner, HSTX (GPIO12-19) along the
# bottom, QSPI/USB/regulator pins on the left, crystal on the right.
P["U20"] = (62, 26, 90)
P["C22"] = (55.25, 22.8, 90)
P["U23"], P["C40"], P["C20"] = (60.55, 14.6, 270), (60.55, 11.4, 180), (60.4, 17.3, 180)
P["C39"], P["R28"] = (55.1, 21.2, 180), (55.6, 19.2, 270)
P["Y1"], P["R20"], P["C35"], P["C36"] = (75.5, 26.0, 0), (71.7, 25.2, 0), (74.4, 29.3, 270), (76.6, 22.7, 90)
P["C23"], P["C24"] = (51.2, 26.4, 0), (51.2, 29.4, 0)
P["C25"], P["C48"], P["C26"] = (57.6, 37.0, 270), (61.35, 37.0, 270), (66.0, 37.0, 270)
P["C28"], P["C29"] = (69.4, 30.6, 0), (72.6, 33.0, 0)
P["C30"], P["C21"], P["C31"] = (64.2, 14.0, 0), (62.3, 18.2, 90), (57.3, 16.4, 0)
# C27 and C47 in a line just under the bus strobes' lanes (preroute.py), which run at y 16.4-19.2
P["C27"], P["C47"] = (69.2, 20.1, 0), (72.4, 20.1, 0)
# PSRAM on QSPI CS1 where the Megabank has its boot flash, by the chip's QSPI pins
P["U21"], P["C37"], P["R21"], P["R29"] = (44, 20, 0), (38, 20, 90), (38, 25, 0), (38, 15.5, 0)
P["R27"], P["R26"] = (47.6, 23.7, 0), (47.6, 26.3, 0)
# RUN and BOOTSEL where v3 has them (top edge, 0.5 in centres)
P["SW3"], P["SW4"] = (72.4, 4, 0), (85.1, 4, 0)
P["R22"], P["R23"] = (72, 9.5, 0), (78.5, 9.5, 0)
P["TP1"], P["TP2"], P["TP3"] = (40, 30.5, 0), (40, 33.5, 0), (40, 36.5, 0)
# spare GPIO39 on a pad (silk.py labels it): above U4, at the end of its lane among the strobes
P["TP4"] = (82.2, 43.5, 0)
# settings EEPROM above the PSRAM, by GPIO42/43 (top row of the chip)
P["U41"], P["C44"] = (47, 9.5, 0), (42, 9.5, 90)
P["R50"], P["R51"] = (52.5, 9.0, 0), (52.5, 11.0, 0)

# ---- right edge: HDMI above, USB-C below (nearer the fingers) ----------------------------
# J2's front face (7.994 mm from its origin) on the board edge at x = 130; its signal pads
# run down x = 118.69, pin 1 (D2+) at the top, 0.5 mm pitch. U40, the TPD12S521, sits
# against them: its pin rows are at the same pitch and in the connector's order, and with
# U40 at y = 20.0 each TMDS and ground row (pins 35-24) is level with J2's pin of the same
# function, so every TMDS line runs straight through U40 into J2. R41-R48, the HSTX series
# resistors, west of U40, stacked the same way (R48, D2+, at the top): the HSTX bundle from
# the RP2354B (preroute.py) reaches them, and they reach U40, without a crossing.
P["J2"] = (130 - 7.994, 21.5, 90)
P["U40"] = (112.3, 20.0, 0)
# U40's supply pins (1, 2 top left; 38, 37 top right) get their 100 nF above it, R49 (LV
# feed) beside C41; the DDC/HPD pull-ups below it, by the pins they serve (17-19 left,
# 20-22 right).
P["R49"], P["C42"], P["C41"] = (104.8, 13.0, 90), (106.6, 13.0, 90), (108.4, 13.0, 90)
P["C43"], P["C45"] = (113.6, 12.6, 90), (115.3, 12.6, 90)
P["R52"], P["R53"], P["R54"] = (106.0, 28.0, 90), (107.7, 28.0, 90), (109.4, 28.0, 90)
P["R57"], P["R55"], P["R56"] = (112.6, 27.6, 90), (114.3, 27.6, 90), (116.0, 27.6, 90)
for k in range(8):
    P[f"R{41 + k}"] = (100.5, 15.4 + 1.6 * (7 - k), 0)
# USB-C as on v3 and the Megabank, mirrored to the right edge; VBUS's diode beside it
P["J1"] = (126.8, 44, 90)
# CC pull-downs, each level with its own pin (CC1 at y 45.25, CC2 at 42.25), so the USB pair
# passes between them (preroute.py)
P["R24"], P["R25"] = (118.5, 46.5, 270), (118.5, 41.5, 90)
P["D2"] = (112.5, 41.0, 90)

# ---- power: the edge supply's diode and the 3.3 V LDO top left --------------------------
P["D1"] = (17, 4.5, 0)
P["U30"], P["C50"], P["C51"] = (29, 7.5, 0), (22.5, 13.0, 0), (34.5, 13.0, 0)
# ---------------------------------------------------------------------------


def sexpr(text):
    """Minimal s-expression parser: returns nested lists of str."""
    tokens = re.findall(r'\(|\)|"(?:[^"\\]|\\.)*"|[^\s()"]+', text)
    stack = [[]]
    for t in tokens:
        if t == '(':
            stack.append([])
        elif t == ')':
            top = stack.pop()
            stack[-1].append(top)
        else:
            stack[-1].append(t[1:-1] if t.startswith('"') else t)
    return stack[0]


def find(node, key):
    return [n for n in node if isinstance(n, list) and n and n[0] == key]


def first(node, key):
    f = find(node, key)
    return f[0] if f else None


def load_netlist(path):
    root = sexpr(open(path).read())[0]
    comps = {}
    for c in find(first(root, "components"), "comp"):
        ref = first(c, "ref")[1]
        dnp = any(len(pr) > 1 and isinstance(pr[1], list) and pr[1][:2] == ["name", "dnp"] for pr in find(c, "property"))
        comps[ref] = {"value": first(c, "value")[1], "footprint": (first(c, "footprint") or ["", ""])[1], "dnp": dnp}
    nets = []
    for n in find(first(root, "nets"), "net"):
        name = first(n, "name")[1]
        nodes = [(first(nd, "ref")[1], first(nd, "pin")[1]) for nd in find(n, "node")]
        nets.append((name, nodes))
    return comps, nets


def load_footprint(fpid):
    lib, name = fpid.split(":")
    path = os.path.join(HW, "lib", lib + ".pretty") if lib == "pvhdmi" else os.path.join(KICAD_FP, lib + ".pretty")
    fp = pcbnew.FootprintLoad(path, name)
    if fp is None:
        raise SystemExit(f"footprint not found: {fpid}")
    return fp


def mm(x, y):
    return pcbnew.VECTOR2I(pcbnew.FromMM(x), pcbnew.FromMM(y))


def main():
    subprocess.run([sys.executable if "KiCad" not in sys.executable else "python3", os.path.join(HERE, "gen_board.py")], check=True)
    subprocess.run([KICAD_CLI, "sch", "export", "netlist", "--format", "kicadsexpr", "--output", NET,
                    os.path.join(HW, "pvhdmi.kicad_sch")], check=True)
    comps, nets = load_netlist(NET)
    board = pcbnew.LoadBoard(PCB)

    # nets
    netinfo = {}
    for name, _ in nets:
        ni = pcbnew.NETINFO_ITEM(board, name)
        board.Add(ni)
        netinfo[name] = ni

    # footprints (P1 already exists in the skeleton)
    fps = {}
    for fp in board.GetFootprints():
        fps[fp.GetReference()] = fp
    park_x = 140.0
    for i, (ref, c) in enumerate(sorted(comps.items())):
        if ref.startswith("#"):
            continue
        if ref in fps:
            continue
        fp = load_footprint(c["footprint"])
        fp.SetReference(ref)
        fp.SetValue(c["value"])
        if c.get("dnp"):
            fp.SetDNP(True)
        if ref in P:
            x, y, rot = P[ref]
        else:
            x, y, rot = park_x, 5 + (i % 40) * 2.5, 0
            print("unplaced (parked):", ref)
        fp.SetPosition(mm(x, y))
        fp.SetOrientationDegrees(rot)
        board.Add(fp)
        fps[ref] = fp

    # pad nets
    pad_index = {}
    for ref, fp in fps.items():
        for pad in fp.Pads():
            pad_index.setdefault((ref, pad.GetNumber()), []).append(pad)
    missing = 0
    for name, nodes in nets:
        for ref, pin in nodes:
            pads = pad_index.get((ref, pin))
            if not pads:
                missing += 1
                print("no pad for", ref, pin)
                continue
            for pad in pads:
                pad.SetNet(netinfo[name])
    print("nets assigned; missing pads:", missing)

    # keepout: no tracks or vias on B.Cu under the RP2350B, as four rectangles
    # around a 4 x 4 mm centre window that leaves the thermal-pad via legal
    # (Freerouting crashes on KiCad's tracks-only "wire_keepout", so this is a full keepout)
    ux, uy = P["U20"][0], P["U20"][1]
    # only the chip body (10 x 10 mm): the 0.4 mm QFN needs vias in its fanout ring
    for name, (x0, y0, x1, y1) in {"L": (-5.3, -5.3, -2.0, 5.3), "R": (2.0, -5.3, 5.3, 5.3),
                                   "T": (-2.0, -5.3, 2.0, -2.0), "B": (-2.0, 2.0, 2.0, 5.3)}.items():
        ko = pcbnew.ZONE(board)
        ko.SetIsRuleArea(True)
        ko.SetDoNotAllowTracks(True)
        ko.SetDoNotAllowVias(True)
        ko.SetLayer(pcbnew.B_Cu)
        ko.SetZoneName("U20_keepout_B_" + name)
        kop = ko.Outline()
        kop.NewOutline()
        for x, y in ((ux + x0, uy + y0), (ux + x1, uy + y0), (ux + x1, uy + y1), (ux + x0, uy + y1)):
            kop.Append(pcbnew.FromMM(x), pcbnew.FromMM(y))
        board.Add(ko)

    # fiducials: the router does not see their 0.6 mm pad clearance, so give each a keepout square
    for fp in board.GetFootprints():
        if not fp.GetReference().startswith("FID"):
            continue
        cx, cy = pcbnew.ToMM(fp.GetPosition().x), pcbnew.ToMM(fp.GetPosition().y)
        ko = pcbnew.ZONE(board)
        ko.SetIsRuleArea(True); ko.SetDoNotAllowTracks(True); ko.SetDoNotAllowVias(True)
        ko.SetDoNotAllowPads(False); ko.SetDoNotAllowFootprints(False); ko.SetDoNotAllowZoneFills(False)
        ko.SetLayer(pcbnew.F_Cu); ko.SetZoneName(fp.GetReference() + "_keepout")
        kop = ko.Outline(); kop.NewOutline()
        for x, y in ((cx - 1.3, cy - 1.3), (cx + 1.3, cy - 1.3), (cx + 1.3, cy + 1.3), (cx - 1.3, cy + 1.3)):
            kop.Append(pcbnew.FromMM(x), pcbnew.FromMM(y))
        board.Add(ko)

    # the tongue: no vias, the connector's contacts slide over it (Freerouting once put one
    # between two fingers, which DRC passes). Tracks may still join the fingers.
    ko = pcbnew.ZONE(board)
    ko.SetIsRuleArea(True); ko.SetDoNotAllowTracks(False); ko.SetDoNotAllowVias(True)
    ko.SetDoNotAllowPads(False); ko.SetDoNotAllowFootprints(False); ko.SetDoNotAllowZoneFills(False)
    ls = pcbnew.LSET(); ls.AddLayer(pcbnew.F_Cu); ls.AddLayer(pcbnew.B_Cu)
    ko.SetLayerSet(ls); ko.SetZoneName("tongue_no_vias")
    kop = ko.Outline(); kop.NewOutline()
    for x, y in ((18.4, BODY_H), (102.2, BODY_H), (102.2, BODY_H + 8.3), (18.4, BODY_H + 8.3)):
        kop.Append(pcbnew.FromMM(x), pcbnew.FromMM(y))
    board.Add(ko)

    # zones: GND on In1.Cu, +3V3 on In2.Cu, covering the body and the tongue
    body_h = BODY_H
    for layer, netname in ((pcbnew.In1_Cu, "GND"), (pcbnew.In2_Cu, "+3V3")):
        z = pcbnew.ZONE(board)
        z.SetLayer(layer)
        z.SetNet(netinfo[netname])
        z.SetZoneName(netname + "_plane")
        outline = z.Outline()
        outline.NewOutline()
        for x, y in ((0.5, 0.5), (129.5, 0.5), (129.5, body_h - 0.5), (101.6, body_h - 0.5), (101.6, body_h + 7.5),
                     (35.2, body_h + 7.5), (35.2, body_h - 0.5), (32.2, body_h - 0.5), (32.2, body_h + 7.5),
                     (19.0, body_h + 7.5), (19.0, body_h - 0.5), (0.5, body_h - 0.5)):
            outline.Append(pcbnew.FromMM(x), pcbnew.FromMM(y))
        z.SetLocalClearance(pcbnew.FromMM(0.25))
        z.SetMinThickness(pcbnew.FromMM(0.25))
        z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
        board.Add(z)
    filler = pcbnew.ZONE_FILLER(board)
    filler.Fill(board.Zones())

    pcbnew.SaveBoard(PCB, board)
    print("saved", PCB, "footprints:", len(board.GetFootprints()), "nets:", board.GetNetCount())


if __name__ == "__main__":
    main()

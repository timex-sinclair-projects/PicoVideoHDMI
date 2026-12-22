#!/usr/bin/env python3
"""Hand routes that must not be left to the autorouter, added (locked) to the
freshly placed board: the RP2350B regulator pins and core supply, and the crystal.
Run with KiCad's Python after gen_layout.py.

Regulator pins (61-65, top of the chip's left side): the on-chip switcher is unused,
so LX is open and FB goes to a GND via; VIN and PGND go straight into C22, whose
ground shares a via with C39; AVDD goes up to its RC filter. USB D-/D+ get their
first jog so they clear the FB track.

Core supply: U23, a 1.2 V LDO above the chip, feeds DVDD pin 51 straight down past
C21 (0.3 mm), with C20 off the side; the spine under the package takes DVDD on to
pins 10 and 32. U23's two VIN pins are linked under its body; its input cap C40
and ground each get a plane via.

Also fixed here: the DVDD spine and supply links under the RP2350B, the fan of its
bottom pad row, the via fan of U1's Z80-side address pins, the HSTX bundle from that fan
to R41-R48 on the bottom layer, and the TMDS lines straight through U40 into J2. Copied from the Megabank without
its PSRAM's BGA fan-out (this board's PSRAM is an SOIC-8 on QSPI).
"""
import math, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from finish_route import Board, pcbnew

HW = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
F = pcbnew.F_Cu


def main():
    B = Board(os.path.join(HW, "pvhdmi.kicad_pcb"))
    B.lock = True
    net = lambda n: next(c for name, c in ((ni.GetNetname(), code) for code, ni in B.b.GetNetsByNetcode().items()) if name.split("/")[-1] == n)
    fails = []

    def route(name, pts, w):
        if not B.polyline(pts, net(name), F, w):
            fails.append((name, pts[0]))

    def via(name, x, y, d=0.6):      # 0.6/0.3: JLCPCB's no-surcharge via
        if B.via_ok(x, y, net(name), d):
            B.add_via(x, y, net(name), d)
        else:
            fails.append((name + " via", (x, y)))

    # ---- regulator pins (61 AVDD, 62 PGND, 63 LX open, 64 VIN, 65 FB to ground) ----
    route("+3V3", [(57.05, 23.4), (55.4, 23.4)], 0.2)
    via("+3V3", 56.0, 23.4)
    route("GND", [(57.05, 22.6), (56.55, 22.6), (56.3, 22.35), (54.05, 22.35)], 0.15)
    route("GND", [(54.05, 22.32), (54.05, 21.45)], 0.25)
    route("GND", [(54.62, 21.2), (54.05, 21.45)], 0.25)
    via("GND", 54.05, 21.45)
    route("GND", [(57.05, 23.8), (56.45, 23.8), (56.25, 24.0), (55.8, 24.0), (54.75, 24.0), (54.3, 23.65)], 0.15)    # FB
    via("GND", 54.2, 23.6)
    route("VREG_AVDD", [(57.05, 22.2), (56.6, 22.2), (56.2, 21.8), (55.75, 21.35)], 0.15)
    route("VREG_AVDD", [(55.6, 20.025), (55.6, 21.0)], 0.2)
    route("USB_DM", [(57.05, 24.2), (56.5, 24.2), (56.25, 24.45), (55.6, 24.45)], 0.2)
    route("USB_DP", [(57.05, 24.6), (56.6, 24.6), (56.35, 24.85), (55.6, 24.85)], 0.2)
    # ---- crystal ----------------------------------------------------------------
    # XIN and XOUT drop one pad lane (0.4 mm) right after the pads: that leaves room for DVDD pin 32's via above them
    route("XIN", [(66.95, 26.2), (67.45, 26.2), (67.85, 26.6), (72.6, 26.6), (72.85, 26.85), (73.8, 26.85)], 0.2)
    route("XIN", [(74.4, 27.3), (74.4, 28.3)], 0.2)
    route("XOUT", [(66.95, 25.8), (67.75, 25.8), (68.15, 26.2), (70.0, 26.2), (70.6, 25.6), (70.9, 25.4)], 0.2)
    route("DVDD", [(66.95, 25.4), (68.2, 25.4), (68.5, 25.5)], 0.15)
    via("DVDD", 68.6, 25.55)
    route("XOUT_R", [(72.525, 25.2), (72.9, 25.6), (73.3, 26.0), (76.6, 26.0), (76.6, 25.5)], 0.2)
    route("XOUT_R", [(76.6, 23.7), (76.6, 24.7)], 0.2)
    # ---- corner supply pins: via on the corner side, so the neighbours' lanes stay open ----
    route("+3V3", [(58.6, 21.05), (58.2, 21.05), (58.2, 20.5), (57.55, 19.85)], 0.15)
    via("+3V3", 57.45, 19.75)
    route("+3V3", [(65.8, 21.05), (65.8, 20.5), (66.4, 19.9)], 0.15)
    via("+3V3", 66.5, 19.8)
    # supply pins linked under the package, in the first band inside the pad row, so the router
    # does not fence in their neighbours with links across the outside of the chip:
    # pin 50 to the corner pins 59/60 (which have the corner via), pins 68/69 to pin 76
    # pin 50 east to corner pin 41, pins 68/69 to pin 76, pin 24 to pin 29 (each group has a via)
    route("+3V3", [(62.2, 21.05), (62.2, 21.72), (65.8, 21.72), (65.8, 21.05)], 0.15)
    route("+3V3", [(57.05, 25.0), (57.05, 25.4), (57.75, 25.4), (57.75, 28.2), (57.05, 28.2)], 0.15)
    route("+3V3", [(66.95, 28.6), (66.3, 28.6), (66.3, 26.6), (66.95, 26.6)], 0.15)
    route("+3V3", [(57.75, 28.2), (57.75, 29.6), (58.3, 30.15), (59.8, 30.15), (59.8, 30.95)], 0.15)      # ...and on to pin 5, whose fan via feeds the 68/69/76 group
    # ---- core supply: U23 (ME6211C12, 1.2 V) above DVDD pin 51 --------------------------
    # pins: 1 VIN (61.5, 13.46), 2 GND (60.55, 13.46), 3 CE (59.6, 13.46), 4 NC, 5 VOUT (61.5, 15.74)
    route("DVDD", [(61.5, 15.74), (61.5, 19.6), (61.8, 19.9)], 0.3)      # VOUT down past C21's left side
    route("DVDD", [(61.8, 19.9), (61.8, 20.65)], 0.25)                   # into pin 51
    route("DVDD", [(61.175, 17.3), (61.5, 17.3)], 0.3)                   # C20, output cap
    route("GND", [(59.92, 17.3), (59.92, 18.2)], 0.25)
    via("GND", 59.92, 18.2)
    route("+3V3", [(59.6, 13.46), (59.6, 14.6), (61.5, 14.6), (61.5, 13.46)], 0.2)     # CE to VIN, under the body
    route("+3V3", [(61.5, 13.46), (61.5, 11.4)], 0.3)                    # VIN to C40
    route("+3V3", [(61.325, 11.4), (61.325, 10.2)], 0.3)
    via("+3V3", 61.325, 10.2)
    route("GND", [(60.55, 13.46), (60.55, 12.3), (60.0, 11.75), (59.775, 11.4)], 0.25)
    route("GND", [(59.775, 11.4), (59.775, 10.2)], 0.3)
    via("GND", 59.775, 10.2)
    # ---- DVDD spine: the 1.2 V core rail from pin 51 to DVDD pins 10 and 32, 0.25 mm under
    # the package (0.2 mm where it enters a 0.2 mm pad)
    route("DVDD", [(58.6, 23.8), (60.0, 22.4), (61.8, 22.4)], 0.25)
    route("DVDD", [(61.8, 22.4), (61.8, 21.05)], 0.2)
    route("DVDD", [(58.6, 23.8), (58.6, 28.9), (59.4, 29.7), (61.8, 29.7)], 0.25)
    route("DVDD", [(61.8, 29.7), (61.8, 30.95)], 0.2)
    route("DVDD", [(61.8, 29.7), (64.0, 29.7), (65.85, 27.85), (65.85, 25.4), (66.4, 25.4)], 0.25)
    route("DVDD", [(66.4, 25.4), (66.95, 25.4)], 0.2)
    route("DVDD", [(61.8, 19.9), (62.3, 19.4), (62.3, 19.0)], 0.2)      # pin 51 to its 100 nF, 2 mm
    # ---- bottom pad row (pins 1-20, all in use): a deterministic fan ----------------------
    # Every pin runs straight out to a staggered depth, turns 45 degrees away from the centre and
    # ends in a via on the line y = YV. Adjacent diagonals are (0.4 + STEP) / sqrt(2) = 0.53 mm
    # apart and the vias 0.75 mm apart: the tightest legal pattern for 0.6 mm vias at 0.4 mm pitch.
    u20 = B.b.FindFootprintByReference("U20")
    bottom = sorted((p for p in u20.Pads() if p.GetNumber().isdigit() and 1 <= int(p.GetNumber()) <= 20), key=lambda p: p.GetPosition().x)
    Y0, STEP, YV = 31.6, 0.35, 35.2
    fan = {}
    for k, pad in enumerate(bottom):
        x, y = pcbnew.ToMM(pad.GetPosition().x), pcbnew.ToMM(pad.GetPosition().y)
        left = k < 10
        yb = Y0 + STEP * (k if left else 19 - k)
        xe = x - (YV - yb) if left else x + (YV - yb)
        name = pad.GetNetname().split("/")[-1]
        route(name, [(x, y), (x, yb), (xe, YV)], 0.15)
        via(name, xe, YV)
        fan[name] = xe
        if name in ("+3V3", "DVDD"):                  # their decoupling cap sits just below the via
            route(name, [(xe, YV), (xe, YV + 1.0)], 0.25)
    # ---- HSTX bundle: fan vias to R41-R48, on the bottom layer ---------------------------
    # Left to the autorouter, the eight HSTX lines fanned diagonally up to the resistors and
    # cut across every bus line leaving the chip's east side; the last one or two never got
    # through. Here they drop from their fan vias, run east together under U1 (0.2 mm tracks,
    # 0.4 mm pitch, each pair side by side), turn north short of the resistors and change
    # layer beside each one. In the order below no two of them cross, and the bus lines cross
    # the bundle on the top layer.
    Bc = pcbnew.B_Cu
    order = ["HSTX_D2_P", "HSTX_D2_N", "HSTX_D1_P", "HSTX_D1_N", "HSTX_D0_P", "HSTX_D0_N", "HSTX_CK_P", "HSTX_CK_N"]
    YB, XN, PITCH, XVIA, XPAD = 36.0, 94.6, 0.4, 98.35, 99.675
    for i, name in enumerate(order):
        yb, xn, yr = YB + PITCH * i, XN + PITCH * i, 15.4 + 1.6 * i     # bundle row, northward run, resistor row
        if not B.polyline([(fan[name], YV), (fan[name], yb), (xn, yb), (xn, yr), (XVIA, yr)], net(name), Bc, 0.2):
            fails.append((name + " bundle", (fan[name], YV)))
        via(name, XVIA, yr)
        route(name, [(XVIA, yr), (XPAD, yr)], 0.2)
    # ---- TMDS: R41-R48 straight through U40 (TPD12S521) into J2 -------------------------
    # U40's pin rows are at J2's pitch and in its order, and level with it, so from U40's
    # west pins on, each TMDS line is one straight track: across under the package (TI:
    # each line's two pins "must be connected together inline on the PCB"), out of the
    # east pin and into J2. The ground rows between the pairs do the same, from U40's
    # west ground pin to J2's shield pin, with a via behind J2. West of U40 the lines fan
    # in from the resistors (1.6 mm pitch) to its pins (0.5 mm): a 45-degree jog each,
    # all starting at the same x, in the same order, so none cross. All on the top layer:
    # no vias on the TMDS lines between the resistors and the connector.
    pad = lambda ref, num: next(p_ for p_ in B.b.FindFootprintByReference(ref).Pads() if p_.GetNumber() == num)
    pos = lambda p_: (pcbnew.ToMM(p_.GetPosition().x), pcbnew.ToMM(p_.GetPosition().y))
    thru = {"TMDS_D2_P": ("4", "35", "1"), "TMDS_D2_N": ("6", "33", "3"), "TMDS_D1_P": ("7", "32", "4"),
            "TMDS_D1_N": ("9", "30", "6"), "TMDS_D0_P": ("10", "29", "7"), "TMDS_D0_N": ("12", "27", "9"),
            "TMDS_CK_P": ("13", "26", "10"), "TMDS_CK_N": ("15", "24", "12")}      # U40 west, U40 east, J2
    XFAN = 102.2
    for i, hs in enumerate(order):                            # the HSTX order: D2+ first
        name = hs.replace("HSTX", "TMDS")
        w, e, j = thru[name]
        xr, yr = pos(pad(f"R{48 - i}", "2"))                  # R48 (D2+) at the top
        xw, yw = pos(pad("U40", w))
        xj, yj = pos(pad("J2", j))
        assert abs(yj - yw) < 0.01, (name, yw, yj)
        d = abs(yw - yr)
        route(name, [(xr, yr), (XFAN, yr), (XFAN + d, yw), (xw, yw), (xj, yj)], 0.2)
    for w, e, j in (("5", "34", "2"), ("8", "31", "5"), ("11", "28", "8"), ("14", "25", "11")):
        xw, yw = pos(pad("U40", w))
        xj, yj = pos(pad("J2", j))
        route("GND", [(xw, yw), (xj, yj), (xj + 2.3, yj)], 0.2)   # via 1.0 mm past J2's pad end
        via("GND", xj + 2.3, yj)
    xw, yw = pos(pad("U40", "3")); xe, ye = pos(pad("U40", "36"))     # the top ground row, pins 3 and 36
    route("GND", [(xw, yw), (xe, ye)], 0.2)

    # ---- DDC and HPD under the TMDS fan --------------------------------------------------
    # U40's DDC and HPD pins (17-19) are at its south-west corner, below the TMDS lines,
    # while the RP2354B sends them from the top row, west of the bus strobes. Left alone,
    # the router took them south through the bus lines. Here each crosses under the TMDS
    # fan on the bottom layer (the ground plane between), from a via above the fan, west
    # of R49, to a via below it by R52-R54; the router joins the ends, so the lines run
    # east along the top of the board as with the first version's U40.
    for k, name in enumerate(("DDC_SCL", "DDC_SDA", "HPD")):
        x = 104.0 + 0.8 * k
        via(name, x, 10.4)
        if not B.polyline([(x, 10.4), (x, 25.8)], net(name), Bc, 0.2):
            fails.append((name + " under the fan", (x, 10.4)))
        via(name, x, 25.8)

    # ---- bus strobes: the RP2354B's top row to U4 -----------------------------------------
    # Pins 49-42 (nCLK_L ... nMREQ_L) and U4's pins 3-9 are in opposite orders, so the lines
    # nest: up from the chip, east above C27 and C47, and south past the crystal into U4,
    # with nCLK_L outermost and nMREQ_L innermost. All on the top layer, no vias, no
    # crossings; the bottom layer under them stays free for the lines that cross. Spare
    # GPIO39 (pin 48) keeps its place in the order and ends on TP4; nCLK_L passes round it.
    strobes = ["nCLK_L", "GP39", "nM1_L", "nRESET_L", "nWR_L", "nRD_L", "nIORQ_L", "nMREQ_L"]
    u4x = {p_.GetNetname().split("/")[-1]: pos(p_) for p_ in B.b.FindFootprintByReference("U4").Pads()}
    for i, name in enumerate(strobes):
        x, y = pos(pad("U20", str(49 - i)))
        yt, yr = 20.0 + 0.02 * i, 16.4 + 0.4 * i              # where it turns 45 degrees, its eastward row
        if name == "nCLK_L":
            (xe, ye), xc = u4x[name], 83.4
            tail = [(xc, 44.4), (xe, 44.4 + xc - xe), (xe, ye)]
        else:
            xc, ye = pos(pad("TP4", "1")) if name == "GP39" else u4x[name]
            tail = [(xc, ye)]
        route(name, [(x, y), (x, yt), (x + yt - yr, yr), (xc - 0.6, yr), (xc, yr + 0.6)] + tail, 0.15)

    # ---- USB pair: R26/R27 to J1 ----------------------------------------------------------
    # D+ and D- side by side (0.2 mm tracks, 0.4 mm pitch) all the way; Freerouting ran them at
    # opposite ends of the board. South from the resistors with D- outside, which puts them
    # in J1's order; east on the bottom layer between the RP2354B's pads and its fan vias,
    # under the strobes and 1.6 mm clear of the HSTX bundle; up at x = 91.6 to cross the
    # bundle's northward run on the top layer, below D2 and between R24 and R25 into J1. There
    # D+ joins its two pads in front of the row and D- behind it.
    def usb(name, layer, pts):
        if not B.polyline(pts, net(name), layer, 0.2):
            fails.append((name + " pair", pts[0]))
    usb("USB_DP_C", F, [(46.77, 26.3), (46.77, 28.0)])
    usb("USB_DM_C", F, [(46.77, 23.7), (46.37, 23.7), (46.0, 24.07), (46.0, 28.0)])
    via("USB_DP_C", 46.77, 28.0); via("USB_DM_C", 46.0, 28.0)
    usb("USB_DP_C", Bc, [(46.77, 28.0), (46.77, 31.0), (49.67, 33.9), (91.25, 33.9), (91.6, 33.55)])
    usb("USB_DM_C", Bc, [(46.0, 28.0), (46.37, 28.37), (46.37, 31.166), (49.504, 34.3), (91.6, 34.3)])
    via("USB_DP_C", 91.6, 33.55); via("USB_DM_C", 91.6, 34.3)
    usb("USB_DP_C", F, [(91.6, 33.55), (91.95, 33.9), (100.6, 33.9), (111.4, 44.7), (113.9, 44.7), (114.25, 44.35),
                        (121.4, 44.35), (121.5, 44.25), (121.7, 44.25), (122.755, 44.25)])
    usb("USB_DP_C", F, [(121.7, 44.25), (121.7, 43.25), (122.755, 43.25)])
    usb("USB_DM_C", F, [(91.6, 34.3), (100.434, 34.3), (111.234, 45.1), (114.066, 45.1), (114.416, 44.75), (122.755, 44.75)])
    usb("USB_DM_C", F, [(122.755, 44.75), (123.55, 44.75), (123.72, 44.58), (123.72, 43.92), (123.55, 43.75), (122.755, 43.75)])

    # supply pins 24/29 (linked under the package above): on v3 pin 29 dropped into the lanes of
    # pads 27/28, spare there, to a via. Here (as on the Megabank) 27/28 are in use, BA10 and BA11, so the link
    # carries on under the package, between the pad row and the DVDD spine, to pin 15, whose fan
    # via is on the plane already. 0.17 mm or more from every pad and from the spine.
    route("+3V3", [(66.3, 28.6), (66.3, 29.85), (65.95, 30.2), (63.8, 30.2), (63.8, 30.95)], 0.15)
    # ---- U1's Z80-side pins (A0-A7): a via fan under its own body ---------------------------
    # U1's bottom pad row faces U2's top row across a 0.8 mm gap, so these pins can only leave
    # under U1, and all of them have to change layer (their fingers are bottom copper). Left to
    # itself the router puts the first few vias right at the pads and now and then seals a
    # neighbour in behind them (A5 one run, A3 another). Two staggered rows: neighbours are
    # 1.03 mm apart centre to centre, and a track (top or bottom) still passes between two vias
    # of the near row, so every via can be left downwards on the bottom layer.
    u1 = B.b.FindFootprintByReference("U1")
    cy = pcbnew.ToMM(u1.GetPosition().y)
    zside = sorted((p for p in u1.Pads() if p.GetNumber().isdigit() and 11 <= int(p.GetNumber()) <= 18), key=lambda p: p.GetPosition().x)
    for k, pad in enumerate(zside):
        x, y = pcbnew.ToMM(pad.GetPosition().x), pcbnew.ToMM(pad.GetPosition().y)
        inward = -1 if cy < y else 1
        yv = round(y + inward * (1.26 if k % 2 == 0 else 2.06), 3)
        name = pad.GetNetname().split("/")[-1]
        route(name, [(x, y), (x, yv)], 0.15)
        via(name, x, yv)
    B.save()
    print("pre-routes added:", len(B.tracks), "tracks,", len(B.vias), "vias; failed:", fails or "none")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())

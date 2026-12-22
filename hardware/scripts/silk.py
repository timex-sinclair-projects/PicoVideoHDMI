#!/usr/bin/env python3
"""Silkscreen pass (run with KiCad's Python, any time after gen_layout.py; routing is not touched).

Front: only what someone handling the board needs. Labels on the connectors, buttons and
test pads, the end fingers' numbers, the ICs' pin 1 marks and the two diodes' outlines
(they mark the cathode). Reference designators and the other part outlines are dropped;
the designators stay on F.Fab for the assembly drawing.

Back: BACK_TITLE in large type over the Timex Sinclair logo (art/Timex_Sinclair_logo.svg).
Ink is the logo's light parts, so on a dark solder mask it reads as drawn: light TIMEX
letters, and SINCLAIR dark in a light panel.
"""
import os, re
import xml.etree.ElementTree as ET
import pcbnew

HW = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PCB = os.path.join(HW, "pvhdmi.kicad_pcb")
LOGO = os.path.join(HW, "art", "Timex_Sinclair_logo.svg")
MM = pcbnew.FromMM

BACK_TITLE = "TS-Pico v3"
TITLE_AT, TITLE_SIZE, TITLE_STROKE = (65.0, 19.5), 11.0, 1.9
LOGO_AT, LOGO_W = (67.3, 38.5), 100.0                  # badge centre (the ink itself is centred on x = 65), width in mm

LABELS = [                                              # text, x, y
    ("RUN", 72.4, 7.6), ("BOOTSEL", 85.1, 7.6),
    ("HDMI", 124.0, 12.0), ("USB-C", 125.0, 37.2),
    ("SWCLK", 36.2, 30.5), ("SWDIO", 36.2, 33.5), ("GND", 37.0, 36.5), ("GP39", 82.2, 41.8),
]


def text(b, s, x, y, layer, size, stroke):
    t = pcbnew.PCB_TEXT(b)
    t.SetText(s); t.SetLayer(layer)
    t.SetTextSize(pcbnew.VECTOR2I(MM(size), MM(size))); t.SetTextThickness(MM(stroke))
    t.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_CENTER); t.SetVertJustify(pcbnew.GR_TEXT_V_ALIGN_CENTER)
    t.SetMirrored(layer == pcbnew.B_SilkS)
    t.SetPosition(pcbnew.VECTOR2I(MM(x), MM(y)))
    b.Add(t)


def subpaths(d):
    """The closed polygons of an SVG path made of m, h, v, l, c and z, all relative (the logo's are)."""
    tok = re.findall(r"[a-zA-Z]|-?(?:\d+\.\d+|\.\d+|\d+)", d)
    out, cur, x, y, i, cmd = [], [], 0.0, 0.0, 0, None
    sx = sy = 0.0
    while i < len(tok):
        if tok[i].isalpha():
            cmd = tok[i]; i += 1
            if cmd == "z":
                out.append(cur); cur = []; x, y = sx, sy
                continue
        if cmd == "h": x += float(tok[i]); i += 1
        elif cmd == "v": y += float(tok[i]); i += 1
        elif cmd in "ml":
            x += float(tok[i]); y += float(tok[i + 1]); i += 2
            if cmd == "m":
                if cur: out.append(cur)
                cur, sx, sy, cmd = [], x, y, "l"
        elif cmd == "c":                                # a cubic curve, as 8 chords
            c = [(x, y)] + [(x + float(tok[i + j]), y + float(tok[i + j + 1])) for j in (0, 2, 4)]; i += 6
            for t in (n / 8 for n in range(1, 8)):
                w = ((1 - t) ** 3, 3 * t * (1 - t) ** 2, 3 * t * t * (1 - t), t ** 3)
                cur.append(tuple(sum(a * q[m] for a, q in zip(w, c)) for m in (0, 1)))
            x, y = c[3]
        else:
            raise ValueError(f"path command {cmd!r}")
        cur.append((x, y))
    if cur: out.append(cur)
    return out


def logo(b):
    paths = [p for p in ET.parse(LOGO).getroot().iter("{http://www.w3.org/2000/svg}path")]
    k = LOGO_W / 902.0                                  # the badge is 902 x 88 units, y up

    def poly(d):
        """A path as a polygon set in board coordinates, mirrored for the back; inner outlines are holes."""
        whole = pcbnew.SHAPE_POLY_SET()
        for n, pts in enumerate(sorted(subpaths(d), key=lambda q: -(max(p[0] for p in q) - min(p[0] for p in q)))):
            one = pcbnew.SHAPE_POLY_SET(); one.NewOutline()
            for x, y in pts:
                one.Append(MM(LOGO_AT[0] - (x - 451.0) * k), MM(LOGO_AT[1] - (y - 44.0) * k))
            whole.BooleanSubtract(one) if n else whole.BooleanAdd(one)
        return whole

    ink = pcbnew.SHAPE_POLY_SET()
    dark = []
    for p in paths:
        if p.get("id") == "path14":                     # the black badge: bare board
            continue
        (ink.BooleanAdd if p.get("fill") else dark.append)(poly(p.get("d")))
    for q in dark:                                      # SINCLAIR, black on the white panel
        ink.BooleanSubtract(q)
    ink.Fracture()
    for i in range(ink.OutlineCount()):
        one = pcbnew.SHAPE_POLY_SET(); one.AddOutline(ink.Outline(i))
        s = pcbnew.PCB_SHAPE(b, pcbnew.SHAPE_T_POLY)
        s.SetPolyShape(one); s.SetFilled(True); s.SetWidth(0); s.SetLayer(pcbnew.B_SilkS)
        b.Add(s)
    return ink.OutlineCount()


def main():
    b = pcbnew.LoadBoard(PCB)
    ours = [d for d in b.GetDrawings() if d.GetLayer() == pcbnew.B_SilkS
            or (d.GetLayer() == pcbnew.F_SilkS and d.GetClass() == "PCB_TEXT" and d.GetText() in {l[0] for l in LABELS})]
    doomed = []
    for f in b.GetFootprints():
        ref = f.GetReference()
        f.Reference().SetVisible(False)
        for g in f.GraphicalItems():
            if g.GetLayer() != pcbnew.F_SilkS:
                continue
            pin1 = g.GetClass() == "PCB_SHAPE" and g.GetShape() == pcbnew.SHAPE_T_POLY
            if not (pin1 or ref in ("P1", "D1", "D2")):
                doomed.append((f, g))
    for s, x, y in LABELS:
        text(b, s, x, y, pcbnew.F_SilkS, 1.0, 0.15)
    text(b, BACK_TITLE, *TITLE_AT, pcbnew.B_SilkS, TITLE_SIZE, TITLE_STROKE)
    n = logo(b)
    for d in ours:                      # last: pcbnew's item lists do not survive a Remove
        b.Remove(d)
    for f, g in doomed:
        f.Remove(g)
    pcbnew.SaveBoard(PCB, b)
    print(f"silk: {len(LABELS)} labels, {len(doomed)} part graphics dropped; back: {BACK_TITLE!r}, logo in {n} shapes")


if __name__ == "__main__":
    main()

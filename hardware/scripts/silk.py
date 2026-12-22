#!/usr/bin/env python3
"""Silkscreen pass (run with KiCad's Python, any time after gen_layout.py; routing is not touched).

Front: only what someone handling the board needs. Labels on the connectors, buttons and
test pads, the end fingers' numbers, the ICs' pin 1 marks and the two diodes' outlines
(they mark the cathode). Reference designators and the other part outlines are dropped;
the designators stay on F.Fab for the assembly drawing.

Back: the PicoVideo "Hi-Def Monitor Interface" badge over the Timex Sinclair logo, which it
is drawn to match (art/). Ink is their light parts, so on a dark solder mask they read as
drawn: light PICOVIDEO and TIMEX, and the other words dark in a light panel.
"""
import math, os, re
import xml.etree.ElementTree as ET
import pcbnew

HW = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PCB = os.path.join(HW, "pvhdmi.kicad_pcb")
MM = pcbnew.FromMM

BACK = [    # file, width and height of its drawing, y axis up?, its ink's centre in x, then on the board: centre y, width (mm)
    ("picovideo-hdmi-badge.svg", 2816.0, 352.0, False, 1431.5, 19.0, 100.0),
    ("Timex_Sinclair_logo.svg", 902.0, 88.0, True, 472.0, 38.5, 100.0),
]
BACK_X = 65.0                                           # both are centred on the board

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
    t.SetPosition(pcbnew.VECTOR2I(MM(x), MM(y)))
    b.Add(t)


def subpaths(d):
    """The closed polygons of an SVG path made of M and L (absolute) or m, h, v, l and c (relative), and z."""
    tok = re.findall(r"[a-zA-Z]|-?(?:\d+\.\d+|\.\d+|\d+)", d)
    out, cur, x, y, i, cmd = [], [], 0.0, 0.0, 0, None
    sx = sy = 0.0
    while i < len(tok):
        if tok[i].isalpha():
            cmd = tok[i]; i += 1
            if cmd in "zZ":
                out.append(cur); cur = []; x, y = sx, sy
                continue
        if cmd == "h": x += float(tok[i]); i += 1
        elif cmd == "v": y += float(tok[i]); i += 1
        elif cmd in "mlML":
            ax, ay = (0.0, 0.0) if cmd.isupper() else (x, y)
            x, y = ax + float(tok[i]), ay + float(tok[i + 1]); i += 2
            if cmd in "mM":
                if cur: out.append(cur)
                cur, sx, sy, cmd = [], x, y, "l" if cmd == "m" else "L"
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


def rounded(e):
    """An SVG rect with equal corner radii, as a polygon."""
    x, y, w, h, r = (float(e.get(k, 0)) for k in ("x", "y", "width", "height", "rx"))
    pts = []
    for cx, cy, a0 in ((x + w - r, y + r, -90), (x + w - r, y + h - r, 0), (x + r, y + h - r, 90), (x + r, y + r, 180)):
        pts += [(cx + r * math.cos(math.radians(a0 + a)), cy + r * math.sin(math.radians(a0 + a))) for a in range(0, 91, 15)]
    return [pts]


def badge(b, file, w, h, up, ink_x, cy, width):
    """Draw a badge's light parts on the back silkscreen, mirrored. Its first shape is the black
    background, left as bare board; later black shapes are cut out of the light ones."""
    k = width / w
    ink = pcbnew.SHAPE_POLY_SET()
    shapes = [e for e in ET.parse(os.path.join(HW, "art", file)).getroot().iter() if e.tag.split("}")[-1] in ("path", "rect")]
    dark = []
    for e in shapes[1:]:
        whole = pcbnew.SHAPE_POLY_SET()
        for pts in (rounded(e) if e.tag.endswith("rect") else subpaths(e.get("d"))):
            one = pcbnew.SHAPE_POLY_SET(); one.NewOutline()
            for x, y in pts:
                one.Append(MM(BACK_X - (x - ink_x) * k), MM(cy + (y - h / 2) * k * (-1 if up else 1)))
            whole.BooleanXor(one)                       # even-odd: an outline inside another is a hole
        if e.get("fill", "#000000") == "#000000":
            dark.append(whole)
        else:
            ink.BooleanAdd(whole)
    for q in dark:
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
    n = [badge(b, *a) for a in BACK]
    for d in ours:                      # last: pcbnew's item lists do not survive a Remove
        b.Remove(d)
    for f, g in doomed:
        f.Remove(g)
    pcbnew.SaveBoard(PCB, b)
    print(f"silk: {len(LABELS)} labels, {len(doomed)} part graphics dropped; back: {len(BACK)} badges in {n} shapes")


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Write the project symbol library, hardware/lib/pvhdmi.kicad_sym, and the HDMI footprint.

  TS2068_Edge        the 2068 edge connector, copied from v3's gen_edge_symbol.py.
                     Pin numbers A1..A32 / B1..B32 (no A6/B6, the keying slot),
                     names per the TS2068 Technical Manual table 2.4.1-1. All pins
                     passive so ERC judges the nets by what is attached on the card.
  TPD12S016          TI's HDMI companion chip: DDC/CEC/HPD level shifting, the
                     connector's 5 V load switch, ESD clamps on the TMDS lines.
Also writes the HDMI receptacle's footprint, lib/pvhdmi.pretty/HDMI_A_SOFNG_HDMI-019S.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_board import SIDE_A, SIDE_B, HW  # noqa: E402

PITCH = 2.54
PIN_LEN = 5.08
FONT = '(effects (font (size 1.27 1.27)))'


def _props(ref, name, fp, descr, kw, top, bottom):
    return [f'    (property "Reference" "{ref}" (at 0 {top:.2f} 0) {FONT})',
            f'    (property "Value" "{name}" (at 0 {bottom:.2f} 0) {FONT})',
            f'    (property "Footprint" "{fp}" (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes)))',
            '    (property "Datasheet" "" (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes)))',
            f'    (property "Description" "{descr}" (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes)))',
            f'    (property "ki_keywords" "{kw}" (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes)))']


def _pin(kind, x, y, ang, name, num):
    return (f'      (pin {kind} line (at {x:.2f} {y:.2f} {ang}) (length {PIN_LEN}) '
            f'(name "{name}" {FONT}) (number "{num}" {FONT}))')


def edge_symbol():
    name, w, rows = "TS2068_Edge", 25.4, 32
    top = (rows - 1) * PITCH / 2
    lines = [f'  (symbol "{name}" (pin_names (offset 1.016)) (exclude_from_sim no) (in_bom yes) (on_board yes)']
    lines += _props("P", name, "pvhdmi:TS2068_EdgeConnector_2x32",
                    "TS2068 rear expansion connector, 2x32 card edge, slot at position 6",
                    "TS2068 Timex Sinclair edge connector", top + 3.81, -top - 3.81)
    lines += [f'    (symbol "{name}_0_1"',
              f'      (rectangle (start {-w/2:.2f} {top + 1.27:.2f}) (end {w/2:.2f} {-top - 1.27:.2f}) (stroke (width 0.254) (type default)) (fill (type background)))',
              '    )', f'    (symbol "{name}_1_1"']
    for i in range(rows):
        pos = i + 1
        if pos == 6:
            continue
        y = top - i * PITCH
        lines.append(_pin("passive", -w/2 - PIN_LEN, y, 0, SIDE_A[i], f"A{pos}"))
        lines.append(_pin("passive", w/2 + PIN_LEN, y, 180, SIDE_B[i], f"B{pos}"))
    lines += ['    )', '  )']
    return lines


# TPD12S016 (TI, TSSOP-24 PW): HDMI companion chip. Pin names from TI's datasheet
# (SLLSE96F, "Pin Functions"); TI lists the TMDS clamps 15-23 as one group, so the
# per-pin order is EasyEDA's (C201665), which follows the HDMI connector's order.
# The TMDS pins are ESD clamps, one pin per line, symmetric, so the order only
# matters for routing.
TPD = [
    ("1", "CEC_A", "bidirectional"), ("2", "SCL_A", "bidirectional"), ("3", "SDA_A", "bidirectional"),
    ("4", "HPD_A", "output"), ("5", "LS_OE", "input"), ("6", "GND", "power_in"),
    ("7", "CEC_B", "bidirectional"), ("8", "SCL_B", "bidirectional"), ("9", "SDA_B", "bidirectional"),
    ("10", "HPD_B", "input"), ("11", "VCC5V", "power_in"), ("12", "CT_HPD", "input"),
    ("13", "5V_OUT", "power_out"), ("14", "GND", "power_in"),
    ("15", "CLK-", "passive"), ("16", "CLK+", "passive"), ("17", "D0-", "passive"), ("18", "D0+", "passive"),
    ("19", "GND", "power_in"), ("20", "D1-", "passive"), ("21", "D1+", "passive"),
    ("22", "D2-", "passive"), ("23", "D2+", "passive"), ("24", "VCCA", "power_in"),
]


def tpd_symbol():
    name, w = "TPD12S016", 20.32
    left = ["CEC_A", "SCL_A", "SDA_A", "HPD_A", "LS_OE", "CT_HPD", "", "VCCA", "VCC5V"]
    right = ["CEC_B", "SCL_B", "SDA_B", "HPD_B", "5V_OUT", "", "CLK-", "CLK+", "D0-", "D0+", "D1-", "D1+", "D2-", "D2+"]
    rows = max(len(left), len(right))
    top = (rows - 1) * PITCH / 2
    bot = -top
    lines = [f'  (symbol "{name}" (pin_names (offset 1.016)) (exclude_from_sim no) (in_bom yes) (on_board yes)']
    lines += _props("U", name, "Package_SO:TSSOP-24_4.4x7.8mm_P0.65mm",
                    "HDMI companion: DDC/CEC/HPD level shift, 5 V load switch, 12-channel ESD (TI TPD12S016, TSSOP-24)",
                    "HDMI ESD level shifter TPD12S016", top + 3.81, bot - 6.35)
    lines += [f'    (symbol "{name}_0_1"',
              f'      (rectangle (start {-w/2:.2f} {top + 1.27:.2f}) (end {w/2:.2f} {bot - 1.27:.2f}) (stroke (width 0.254) (type default)) (fill (type background)))',
              '    )', f'    (symbol "{name}_1_1"']
    by = {}
    for num, nm, kind in TPD:
        by.setdefault(nm, []).append((num, kind))
    for i, nm in enumerate(left):
        if nm:
            num, kind = by[nm][0]
            lines.append(_pin(kind, -w/2 - PIN_LEN, top - i * PITCH, 0, nm, num))
    for i, nm in enumerate(right):
        if nm:
            num, kind = by[nm][0]
            lines.append(_pin(kind, w/2 + PIN_LEN, top - i * PITCH, 180, nm, num))
    for k, (num, kind) in enumerate(by["GND"]):
        lines.append(_pin(kind, -2.54 + 2.54 * k, bot - 1.27 - PIN_LEN, 90, "GND", num))
    lines += ['    )', '  )']
    return lines


def hdmi_footprint():
    """SOFNG HDMI-019S (LCSC C111617), type A receptacle, right angle, SMD signal row.
    From EasyEDA's footprint for C111617 (10 mil units, converted): 19 pads 0.25 x 1.60 mm
    at 0.5 mm pitch, pin 1 at +x; four plated shell legs. Origin is EasyEDA's. The
    receptacle opens towards +y; its front face is 8.02 mm from the origin (silk line),
    which goes on the board edge."""
    name = "HDMI_A_SOFNG_HDMI-019S"
    U = 0.254
    ox, oy = 4000.0, 3012.269
    out = [f'(footprint "{name}"', '  (version 20241229) (generator "gen_symbols.py") (generator_version "1")',
           '  (layer "F.Cu")',
           '  (descr "HDMI type A receptacle, right angle, SMD, SOFNG HDMI-019S (LCSC C111617); pads from EasyEDA. Front face at y = +8.02 mm")',
           '  (tags "HDMI type A receptacle")',
           '  (property "Reference" "REF**" (at 0 -6 0) (layer "F.SilkS") (effects (font (size 1 1) (thickness 0.15))))',
           f'  (property "Value" "{name}" (at 0 10 0) (layer "F.Fab") (effects (font (size 1 1) (thickness 0.15))))',
           '  (attr smd)']
    for k in range(19):
        num = k + 1
        x = (4017.72 - k * 1.969 - ox) * U
        y = (2998.819 - oy) * U
        out.append(f'  (pad "{num}" smd roundrect (at {x:.4f} {y:.4f}) (size 0.25 1.6) (roundrect_rratio 0.15) (layers "F.Cu" "F.Mask" "F.Paste"))')
    for (ex, ey, pw, ph, sl) in ((4028.543, 3025.719, 5.9055, 10.63, 4.7245), (3971.457, 3025.719, 5.9055, 10.63, 4.7245),
                                 (4028.543, 3002.096, 5.9055, 12.992, 7.0865), (3971.457, 3002.096, 5.9055, 12.992, 7.0865)):
        x, y = (ex - ox) * U, (ey - oy) * U
        d = 2 * 1.7717 * U
        out.append(f'  (pad "SH" thru_hole oval (at {x:.4f} {y:.4f}) (size {pw * U:.3f} {ph * U:.3f}) (drill oval {d:.3f} {d + sl * U:.3f}) (layers "*.Cu" "*.Mask"))')
    hw, front, back = 7.5, 8.016, -4.2
    for (x0, y0, x1, y1) in ((-hw, front, hw, front), (-hw, front, -hw, 5.0), (hw, front, hw, 5.0)):
        out.append(f'  (fp_line (start {x0:.2f} {y0:.2f}) (end {x1:.2f} {y1:.2f}) (stroke (width 0.12) (type solid)) (layer "F.SilkS"))')
    out.append(f'  (fp_rect (start {-hw:.2f} {back:.2f}) (end {hw:.2f} {front:.2f}) (stroke (width 0.1) (type solid)) (fill no) (layer "F.Fab"))')
    out.append(f'  (fp_rect (start {-8.0:.2f} {back - 0.4:.2f}) (end {8.0:.2f} {front + 0.3:.2f}) (stroke (width 0.05) (type solid)) (fill no) (layer "F.CrtYd"))')
    out.append(f'  (fp_text user "board edge" (at 0 {front - 0.8:.2f} 0) (layer "F.Fab") (effects (font (size 0.6 0.6) (thickness 0.1))))')
    out.append(')')
    path = os.path.join(HW, "lib", "pvhdmi.pretty", name + ".kicad_mod")
    with open(path, "w") as f:
        f.write("\n".join(out) + "\n")
    print("wrote", path)


def main():
    lines = ['(kicad_symbol_lib (version 20241209) (generator "gen_symbols.py") (generator_version "1")']
    lines += edge_symbol() + tpd_symbol() + [')']
    path = os.path.join(HW, "lib", "pvhdmi.kicad_sym")
    with open(path, "w") as f:
        f.write("\n".join(lines) + "\n")
    print("wrote", path)
    hdmi_footprint()


if __name__ == "__main__":
    main()

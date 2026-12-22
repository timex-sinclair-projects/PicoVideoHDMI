#!/usr/bin/env python3
"""Write the project symbol library, hardware/lib/pvhdmi.kicad_sym, and the HDMI footprint.

  TS2068_Edge        the 2068 edge connector, copied from v3's gen_edge_symbol.py.
                     Pin numbers A1..A32 / B1..B32 (no A6/B6, the keying slot),
                     names per the TS2068 Technical Manual table 2.4.1-1. All pins
                     passive so ERC judges the nets by what is attached on the card.
  TPD12S521          TI's HDMI transmitter port protection: DDC/CEC/HPD level
                     shifting, the connector's 55 mA 5 V, flow-through ESD clamps
                     on the TMDS lines.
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


# TPD12S521 (TI, TSSOP-38 DBT, 0.5 mm pitch): HDMI transmitter port protection. Pin
# names and numbers from TI's datasheet (SLVS639F, section 6, checked 2026-12-21). Each
# TMDS line has a pin on each side (D2+ on 4 and 35, ...), which TI says "must be
# connected together inline on the PCB": the line runs under the package from one to
# the other. The TMDS and GND rows follow the HDMI connector's pin order at its pitch.
TPD_LEFT = [  # pins 1-19, top to bottom
    ("1", "5V_SUPPLY", "power_in"), ("2", "LV_SUPPLY", "passive"), ("3", "GND", "power_in"),  # LV: a 5 uA bias input, fed through R49
    ("4", "D2+", "passive"), ("5", "GND", "power_in"), ("6", "D2-", "passive"),
    ("7", "D1+", "passive"), ("8", "GND", "power_in"), ("9", "D1-", "passive"),
    ("10", "D0+", "passive"), ("11", "GND", "power_in"), ("12", "D0-", "passive"),
    ("13", "CK+", "passive"), ("14", "GND", "power_in"), ("15", "CK-", "passive"),
    ("16", "CEC_IN", "passive"), ("17", "DDC_CLK_IN", "passive"), ("18", "DDC_DAT_IN", "passive"),
    ("19", "HPD_IN", "passive"),
]
TPD_RIGHT = [  # pins 38-20, top to bottom
    ("38", "5V_OUT", "power_out"), ("37", "ESD_BYP", "passive"), ("36", "GND", "power_in"),
    ("35", "D2+", "passive"), ("34", "GND", "power_in"), ("33", "D2-", "passive"),
    ("32", "D1+", "passive"), ("31", "GND", "power_in"), ("30", "D1-", "passive"),
    ("29", "D0+", "passive"), ("28", "GND", "power_in"), ("27", "D0-", "passive"),
    ("26", "CK+", "passive"), ("25", "GND", "power_in"), ("24", "CK-", "passive"),
    ("23", "CEC_OUT", "passive"), ("22", "DDC_CLK_OUT", "passive"), ("21", "DDC_DAT_OUT", "passive"),
    ("20", "HPD_OUT", "passive"),
]


def tpd_symbol():
    name, w = "TPD12S521", 22.86
    rows = len(TPD_LEFT)
    top = (rows - 1) * PITCH / 2
    bot = -top
    lines = [f'  (symbol "{name}" (pin_names (offset 1.016)) (exclude_from_sim no) (in_bom yes) (on_board yes)']
    lines += _props("U", name, "Package_SO:TSSOP-38_4.4x9.7mm_P0.5mm",
                    "HDMI transmitter port protection: DDC/CEC/HPD level shift, 55 mA 5 V output, flow-through TMDS ESD (TI TPD12S521, TSSOP-38)",
                    "HDMI ESD level shifter TPD12S521", top + 3.81, bot - 3.81)
    lines += [f'    (symbol "{name}_0_1"',
              f'      (rectangle (start {-w/2:.2f} {top + 1.27:.2f}) (end {w/2:.2f} {bot - 1.27:.2f}) (stroke (width 0.254) (type default)) (fill (type background)))',
              '    )', f'    (symbol "{name}_1_1"']
    for i, (num, nm, kind) in enumerate(TPD_LEFT):
        lines.append(_pin(kind, -w/2 - PIN_LEN, top - i * PITCH, 0, nm, num))
    for i, (num, nm, kind) in enumerate(TPD_RIGHT):
        lines.append(_pin(kind, w/2 + PIN_LEN, top - i * PITCH, 180, nm, num))
    lines += ['    )', '  )']
    return lines


def hdmi_footprint():
    """SOFNG HDMI-019S (LCSC C111617), type A receptacle, right angle, SMD signal row.
    Land pattern from SOFNG's datasheet (recommended PCB layout, page 2), checked
    2026-12-21: 19 pads 0.30 x 2.60 mm at 0.5 mm pitch, pin 1 at +x, their centre line
    0.76 mm behind the rear legs' slots; plated slots 0.9 x 2.7 (rear) and 0.9 x 1.70
    (front), 14.50 mm apart across, 6.0 mm front to back; the front slots 4.55 mm from
    the connector edge. The origin is EasyEDA's (the rear slots at y = -2.556), kept so
    the placement is unchanged. The receptacle opens towards +y; its front face (silk
    line) goes on the board edge."""
    name = "HDMI_A_SOFNG_HDMI-019S"
    YR = -2.556                       # rear slots
    YF = YR + 6.0                     # front slots
    YP = YR - 0.76                    # signal pads' centre line
    out = [f'(footprint "{name}"', '  (version 20241229) (generator "gen_symbols.py") (generator_version "1")',
           '  (layer "F.Cu")',
           f'  (descr "HDMI type A receptacle, right angle, SMD, SOFNG HDMI-019S (LCSC C111617); land pattern from SOFNG\'s datasheet. Front face at y = +{YF + 4.55:.3f} mm")',
           '  (tags "HDMI type A receptacle")',
           '  (property "Reference" "REF**" (at 0 -6 0) (layer "F.SilkS") (effects (font (size 1 1) (thickness 0.15))))',
           f'  (property "Value" "{name}" (at 0 10 0) (layer "F.Fab") (effects (font (size 1 1) (thickness 0.15))))',
           '  (attr smd)']
    for k in range(19):
        out.append(f'  (pad "{k + 1}" smd roundrect (at {4.5 - 0.5 * k:.4f} {YP:.4f}) (size 0.3 2.6) (roundrect_rratio 0.15) (layers "F.Cu" "F.Mask" "F.Paste"))')
    for x in (7.25, -7.25):           # copper 0.3 mm round each slot
        out.append(f'  (pad "SH" thru_hole oval (at {x:.4f} {YR:.4f}) (size 1.5 3.3) (drill oval 0.9 2.7) (layers "*.Cu" "*.Mask"))')
        out.append(f'  (pad "SH" thru_hole oval (at {x:.4f} {YF:.4f}) (size 1.5 2.3) (drill oval 0.9 1.7) (layers "*.Cu" "*.Mask"))')
    hw, front, back = 7.5, round(YF + 4.55, 3), -4.7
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

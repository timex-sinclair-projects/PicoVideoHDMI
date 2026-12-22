#!/usr/bin/env python3
"""Generate video.kicad_sch: HDMI out and the settings EEPROM.

  J2        HDMI type A receptacle, right angle, on the board's right edge (SOFNG HDMI-019S)
  R41-R48   270 R in series with each HSTX pin (HSTX_* -> TMDS_*), as on many RP2350 DVI
            boards (proposal, open question 1: confirm the eye on the first board)
  U40       TPD12S521 (TSSOP-38): flow-through ESD clamps on the eight TMDS lines (each
            line enters on one side of the package and leaves on the other, inline);
            DDC (EDID) and HPD shifted between the connector's 5 V and 3.3 V; the
            connector's 5 V from its 55 mA output. No enable pin: always on.
  R49       10 k feeding LV_SUPPLY from +3V3; R52/R53 47 k DDC pull-ups and R54 100 k
            HPD pull-up on the RP2354B side; R55/R56 1k8 DDC pull-ups to 5 V and R57
            10 k HPD pull-down on the connector side (TI's figure 2; 1.7 k there).
            C41 LV_SUPPLY, C42 5V_SUPPLY, C43 5V_OUT, C45 ESD_BYP, 100 nF each.
  U41       24C32 settings EEPROM at 50h on I2C1 (GPIO42/43), the OpenSpand card's:
            gamma and the normal colors' level at 0FF0h-0FF3h
  R50, R51  2k2 I2C pull-ups for the EEPROM
CEC is not used: the TPD12S521's CEC pins and J2's CEC pin are left open.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from schlib import Sheet  # noqa: E402

R0603 = "Resistor_SMD:R_0603_1608Metric"
C0603 = "Capacitor_SMD:C_0603_1608Metric"
SOIC8 = "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm"
OUT, IN, BI = "output", "input", "bidirectional"

LANES = [("CK", "CLK"), ("D0", "D0"), ("D1", "D1"), ("D2", "D2")]


def main():
    s = Sheet("pvhdmi.kicad_sch", "video.kicad_sch", "PicoVideo HDMI: Video")
    s.text("HDMI: HSTX (GPIO12-19) -> 270 R -> TMDS pairs -> J2, with U40 clamping each TMDS line on its way through. 640 x 480 at 60 Hz today.", 20, 285, 2.5)
    s.text("Route each TMDS pair as a 100 R differential pair, short, on one layer over solid ground. U40 sits against J2: each line runs straight through it.", 20, 290, 2.0)
    s.power("+3V3", 330, 30, "#PWR30", flag=False)
    s.power("GND", 360, 40, "#PWR31", flag=False)
    s.power("+5V", 390, 30, "#PWR32", flag=False)

    # ---- series resistors ---------------------------------------------------------
    k = 0
    for lane, _ in LANES:
        for pol in ("N", "P"):
            R = s.place("Device:R", f"R{41 + k}", "270", R0603, 60, 40 + 12 * k)
            s.glabel(f"HSTX_{lane}_{pol}", R.pin("1"), IN)
            s.label(f"TMDS_{lane}_{pol}", R.pin("2"))
            k += 1

    # ---- J2 HDMI receptacle -----------------------------------------------------------
    J = s.place("Connector:HDMI_A", "J2", "HDMI-019S", "pvhdmi:HDMI_A_SOFNG_HDMI-019S", 250, 100)
    for lane, nm in LANES:
        pre = "CK" if lane == "CK" else lane
        s.label(f"TMDS_{lane}_P", J.pin(f"{pre}+")); s.label(f"TMDS_{lane}_N", J.pin(f"{pre}-"))
        s.label("GND", J.pin(f"{pre}S"))
    s.nc(J.pin("CEC")); s.nc(J.pin("UTILITY"))
    s.label("HDMI_SCL", J.pin("SCL")); s.label("HDMI_SDA", J.pin("SDA"))
    s.label("GND", J.pin("GND")); s.label("HDMI_5V", J.pin("+5V")); s.label("HDMI_HPD", J.pin("HPD"))
    s.label("GND", J.pin("SH"))

    # ---- U40 TPD12S521 ----------------------------------------------------------------
    U = s.place("pvhdmi:TPD12S521", "U40", "TPD12S521DBTR", "Package_SO:TSSOP-38_4.4x9.7mm_P0.5mm", 150, 100)
    for lane, _ in LANES:                     # both pins of each line: joined under the package
        for pol, sign in (("P", "+"), ("N", "-")):
            for num in {"D2+": ("4", "35"), "D2-": ("6", "33"), "D1+": ("7", "32"), "D1-": ("9", "30"),
                        "D0+": ("10", "29"), "D0-": ("12", "27"), "CK+": ("13", "26"), "CK-": ("15", "24")}[f"{lane}{sign}"]:
                s.label(f"TMDS_{lane}_{pol}", U.pin(num))
    for num in ("3", "5", "8", "11", "14", "25", "28", "31", "34", "36"):
        s.label("GND", U.pin(num))
    s.label("+5V", U.pin("1")); s.label("TPD_LV", U.pin("2"))
    s.label("HDMI_5V", U.pin("38")); s.label("TPD_BYP", U.pin("37"))
    s.nc(U.pin("16")); s.nc(U.pin("23"))      # CEC unused
    s.glabel("DDC_SCL", U.pin("17"), IN); s.glabel("DDC_SDA", U.pin("18"), BI); s.glabel("HPD", U.pin("19"), OUT)
    s.label("HDMI_SCL", U.pin("22")); s.label("HDMI_SDA", U.pin("21")); s.label("HDMI_HPD", U.pin("20"))
    for j, (ref, net) in enumerate((("C41", "TPD_LV"), ("C42", "+5V"), ("C43", "HDMI_5V"), ("C45", "TPD_BYP"))):
        C = s.place("Device:C", ref, "100n", C0603, 110 + 12 * j, 160)
        s.label(net, C.pin("1")); s.label("GND", C.pin("2"))
    for j, (ref, val, top, bottom) in enumerate((
            ("R49", "10k", "+3V3", "TPD_LV"),
            ("R52", "47k", "+3V3", "DDC_SCL"), ("R53", "47k", "+3V3", "DDC_SDA"), ("R54", "100k", "+3V3", "HPD"),
            ("R55", "1k8", "+5V", "HDMI_SCL"), ("R56", "1k8", "+5V", "HDMI_SDA"), ("R57", "10k", "HDMI_HPD", "GND"))):
        R = s.place("Device:R", ref, val, R0603, 170 + 12 * j, 160)
        s.label(top, R.pin("1"))
        if bottom in ("DDC_SCL", "DDC_SDA", "HPD"):
            s.glabel(bottom, R.pin("2"), BI)
        else:
            s.label(bottom, R.pin("2"))
    s.text("As TI's figure 2 (SLVS639F): R49 feeds LV_SUPPLY; R52-R54 pull the RP2354B side up to 3.3 V; R55/R56 pull DDC up to 5 V on the connector side, R57 holds HPD low with no display.", 110, 175, 1.5)

    # ---- U41 settings EEPROM ------------------------------------------------------------
    E = s.place("Memory_EEPROM:24LC32", "U41", "AT24C32D-SSHM-T", SOIC8, 150, 220)
    for pin in ("A0", "A1", "A2", "WP"):
        s.label("GND", E.pin(pin))
    s.glabel("EE_SDA", E.pin("SDA"), BI); s.glabel("EE_SCL", E.pin("SCL"), IN)
    s.label("+3V3", E.pin("VCC")); s.label("GND", E.pin("GND"))
    C44 = s.place("Device:C", "C44", "100n", C0603, 180, 220)
    s.label("+3V3", C44.pin("1")); s.label("GND", C44.pin("2"))
    for j, (ref, net) in enumerate((("R50", "EE_SDA"), ("R51", "EE_SCL"))):
        R = s.place("Device:R", ref, "2k2", R0603, 200 + 12 * j, 220)
        s.label("+3V3", R.pin("1")); s.glabel(net, R.pin("2"), BI)
    s.text("U41: 24C32 at 50h (A0-A2 low), WP low. Settings at 0FF0h-0FF3h ('G', gamma x 10, 'N', normal level).", 110, 240, 1.5)

    s.write()
    print("wrote video.kicad_sch")


if __name__ == "__main__":
    main()

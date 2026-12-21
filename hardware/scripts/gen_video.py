#!/usr/bin/env python3
"""Generate video.kicad_sch: HDMI out and the settings EEPROM.

  J2        HDMI type A receptacle, right angle, on the board's right edge (SOFNG HDMI-019S)
  R41-R48   270 R in series with each HSTX pin (HSTX_* -> TMDS_*), as on many RP2350 DVI
            boards (proposal, open question 1: confirm the eye on the first board)
  U40       TPD12S016: ESD clamps on the eight TMDS lines; DDC (EDID) and HPD shifted
            between the connector's 5 V and 3.3 V; the connector's 5 V through its
            55 mA load switch. LS_OE and CT_HPD tied together on HDMI_EN (GPIO46).
  R49       HDMI_EN pull-up: HDMI is on without firmware support, as today's firmware
            never drives GPIO46
  U41       24C32 settings EEPROM at 50h on I2C1 (GPIO42/43), the OpenSpand card's:
            gamma and the normal colors' level at 0FF0h-0FF3h
  R50, R51  2k2 I2C pull-ups for the EEPROM
DDC needs no external pull-ups: the TPD12S016 has 10 k on its A side (to VCCA) and
1.75 k on its B side (to 5V_OUT). CEC is not used: CEC_B goes to the connector so it
is clamped, CEC_A is open.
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
    s.text("HDMI: HSTX (GPIO12-19) -> 270 R -> TMDS pairs -> J2, with U40 clamping each TMDS line. 640 x 480 at 60 Hz today.", 20, 285, 2.5)
    s.text("Route each TMDS pair as a 100 R differential pair, short, on one layer over solid ground. U40 sits by J2.", 20, 290, 2.0)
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
    s.label("HDMI_CEC", J.pin("CEC")); s.nc(J.pin("UTILITY"))
    s.label("HDMI_SCL", J.pin("SCL")); s.label("HDMI_SDA", J.pin("SDA"))
    s.label("GND", J.pin("GND")); s.label("HDMI_5V", J.pin("+5V")); s.label("HDMI_HPD", J.pin("HPD"))
    s.label("GND", J.pin("SH"))

    # ---- U40 TPD12S016 ----------------------------------------------------------------
    U = s.place("pvhdmi:TPD12S016", "U40", "TPD12S016PWR", "Package_SO:TSSOP-24_4.4x7.8mm_P0.65mm", 150, 100)
    s.nc(U.pin("CEC_A"))
    s.glabel("DDC_SCL", U.pin("SCL_A"), IN); s.glabel("DDC_SDA", U.pin("SDA_A"), BI)
    s.glabel("HPD", U.pin("HPD_A"), OUT)
    s.glabel("HDMI_EN", U.pin("LS_OE"), IN); s.glabel("HDMI_EN", U.pin("CT_HPD"), IN)
    s.label("+3V3", U.pin("VCCA")); s.label("+5V", U.pin("VCC5V"))
    s.label("HDMI_CEC", U.pin("CEC_B")); s.label("HDMI_SCL", U.pin("SCL_B")); s.label("HDMI_SDA", U.pin("SDA_B"))
    s.label("HDMI_HPD", U.pin("HPD_B")); s.label("HDMI_5V", U.pin("5V_OUT"))
    for lane, nm in LANES:
        s.label(f"TMDS_{lane}_P", U.pin(f"{nm}+")); s.label(f"TMDS_{lane}_N", U.pin(f"{nm}-"))
    for num in ("6", "14", "19"):
        s.label("GND", U.pin(num))
    for j, (ref, net) in enumerate((("C41", "+3V3"), ("C42", "+5V"), ("C43", "HDMI_5V"))):
        C = s.place("Device:C", ref, "100n", C0603, 120 + 12 * j, 160)
        s.label(net, C.pin("1")); s.label("GND", C.pin("2"))
    R49 = s.place("Device:R", "R49", "10k", R0603, 170, 160)
    s.label("+3V3", R49.pin("1")); s.glabel("HDMI_EN", R49.pin("2"), IN)
    s.text("C41 VCCA, C42 VCC5V, C43 5V_OUT, 100 nF each at the pins. R49: HDMI_EN on by default; the firmware may drive GPIO46 low to switch the port off.", 110, 175, 1.5)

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

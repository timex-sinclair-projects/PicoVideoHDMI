#!/usr/bin/env python3
"""Generate mcu.kicad_sch: the RP2354B and its PSRAM.

The core circuit is the Megabank's (itself v3's), copied with its reference designators
so that the placement and pre-routes (crystal, QFN fan-out, DVDD) carry over: U20, C22 at
VREG_VIN, R28/C39 AVDD filter, Y1/R20/C35/C36 crystal, C21/C23-C31/C47/C48 decoupling,
U23 the 1.2 V DVDD LDO with C40/C20, J1 USB-C, SW3 RUN, SW4 BOOTSEL, TP1-TP3 SWD pads.

Changed from the Megabank: U20 is an RP2354B, an RP2350B with 2 MB of flash stacked
inside on QSPI CS0, so there is no flash chip. U21 is now the PSRAM, an APS6404L
(8 MB QSPI) on the same QSPI pins with its chip select on GPIO47 (QMI CS1), as on v3's
U22; R29 holds its CS high until the firmware sets up the QMI. The write-protect switch,
the revision strap and the second test pad are gone.

GPIO map: the OpenSpand card's, which the firmware already uses (busSnoop.c), plus the
new board's pins (docs/board-proposal.md, "GPIO budget"):
  GPIO0-7    SD0-SD7        board-side data, through U3
  GPIO8-11   BA0-BA3
  GPIO12-19  HSTX           CK-, CK+, D0-, D0+, D1-, D1+, D2-, D2+ (firmware hstx_lane/hstx_minus)
  GPIO20-31  BA15-BA4       reversed, so one RBIT recovers A4-A15
  GPIO32     ANS            answer an IN: U3's DIR, and its enable through U5 (R1 pull-down)
  GPIO33-38  nMREQ_L nIORQ_L nRD_L nWR_L nRESET_L nM1_L
  GPIO39     GP39           spare, on test pad TP4
  GPIO40     nCLK_L         the 2068's /CLK, through U4 (the firmware's power detect)
  GPIO41     HPD            hot-plug detect from the TPD12S016
  GPIO42-43  EE_SDA EE_SCL  I2C1: the settings EEPROM (24C32 at 50h)
  GPIO44-45  DDC_SDA DDC_SCL I2C0: the display's EDID, through the TPD12S016
  GPIO46     HDMI_EN        the TPD12S016's LS_OE and CT_HPD (pulled up: on by default)
  GPIO47     PSRAM_CS       QMI CS1n
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from schlib import Sheet  # noqa: E402

R0603 = "Resistor_SMD:R_0603_1608Metric"
C0603 = "Capacitor_SMD:C_0603_1608Metric"
SOT23_5 = "Package_TO_SOT_SMD:SOT-23-5"
C0402 = "Capacitor_SMD:C_0402_1005Metric"
SW_FP = "Button_Switch_SMD:SW_Push_1P1T_XKB_TS-1187A"
SLIDE_FP = "Button_Switch_SMD:SW_SPDT_Shouhan_MSK12C02"
TP_FP = "TestPoint:TestPoint_Pad_1.5x1.5mm"

OUT, IN, BI = "output", "input", "bidirectional"

# GPIO number -> (net, shape)
HSTX = ["HSTX_CK_N", "HSTX_CK_P", "HSTX_D0_N", "HSTX_D0_P", "HSTX_D1_N", "HSTX_D1_P", "HSTX_D2_N", "HSTX_D2_P"]
GPIO = {
    **{i: (f"SD{i}", BI) for i in range(8)},
    **{8 + i: (f"BA{i}", IN) for i in range(4)},
    **{12 + i: (HSTX[i], OUT) for i in range(8)},
    **{20 + i: (f"BA{15 - i}", IN) for i in range(12)},
    32: ("ANS", OUT),
    33: ("nMREQ_L", IN), 34: ("nIORQ_L", IN), 35: ("nRD_L", IN), 36: ("nWR_L", IN),
    37: ("nRESET_L", IN), 38: ("nM1_L", IN),
    40: ("nCLK_L", IN), 41: ("HPD", IN),
    42: ("EE_SDA", BI), 43: ("EE_SCL", OUT), 44: ("DDC_SDA", BI), 45: ("DDC_SCL", OUT),
    46: ("HDMI_EN", OUT), 47: ("PSRAM_CS", OUT),
}
TEST = {39: "GP39"}                      # spare, brought out to TP4
SPARE = [g for g in range(48) if g not in GPIO and g not in TEST]


def main():
    s = Sheet("pvhdmi.kicad_sch", "mcu.kicad_sch", "PicoVideo HDMI: RP2354B")
    s.text("RP2354B core per the RP2350 hardware design guide, as on v3 and the Megabank, DVDD from an LDO (U23). Flash is inside the RP2354B (QSPI CS0); U21 PSRAM on CS1.", 20, 285, 2.5)
    s.text("GPIO map in scripts/gen_mcu.py (the OpenSpand card's). USB-C: firmware and the serial console; VBUS to the power sheet so the board runs from USB on the bench.", 20, 290, 2.0)

    s.power("+3V3", 300, 30, "#PWR05", flag=False)
    s.power("GND", 330, 40, "#PWR06", flag=False)

    # ---- U20 RP2350B ---------------------------------------------------------------
    U = s.place("MCU_RaspberryPi:RP2354B", "U20", "RP2354B", "Package_DFN_QFN:QFN-80-1EP_10x10mm_P0.4mm_EP3.4x3.4mm", 130, 150)
    names = U.names()
    by_name = {}
    for num, nm in names.items():
        by_name.setdefault(nm.split("/")[0], num)
    for g, (net, shape) in GPIO.items():
        s.glabel(net, U.pin(by_name[f"GPIO{g}"]), shape)
    for g, net in TEST.items():
        s.label(net, U.pin(by_name[f"GPIO{g}"]))
    for g in SPARE:
        s.nc(U.pin(by_name[f"GPIO{g}"]))
    for num, nm in names.items():
        if nm in ("IOVDD", "QSPI_IOVDD", "USB_OTP_VDD", "ADC_AVDD", "VREG_VIN"):
            s.label("+3V3", U.pin(num))
        elif nm == "VREG_AVDD":
            s.label("VREG_AVDD", U.pin(num))
        elif nm in ("GND", "VREG_PGND"):
            s.label("GND", U.pin(num))
        elif nm == "DVDD":
            s.label("DVDD", U.pin(num))
    s.nc(U.pin(by_name["VREG_LX"]))                 # on-chip switcher unused: no inductor
    s.label("GND", U.pin(by_name["VREG_FB"]))       # datasheet 6.3.7: FB to ground when DVDD comes from outside
    s.label("XIN", U.pin(by_name["XIN"])); s.label("XOUT", U.pin(by_name["XOUT"]))
    s.label("SWCLK", U.pin(by_name["SWCLK"])); s.label("SWDIO", U.pin(by_name["SWDIO"]))
    s.label("RUN", U.pin(by_name["RUN"]))
    s.label("USB_DM", U.pin(by_name["USB_DM"])); s.label("USB_DP", U.pin(by_name["USB_DP"]))
    for nm in ("QSPI_SD0", "QSPI_SD1", "QSPI_SD2", "QSPI_SD3", "QSPI_SCLK"):
        s.label(nm, U.pin(by_name[nm]))
    s.label("nQSPI_SS", U.pin(by_name["~{QSPI_SS}"]))

    # ---- core supply: ME6211C12 LDO (U23) -> DVDD 1.2 V, in place of the on-chip switcher ----------
    # The switcher's inductor (Abracon AOTA-B201610, L1 on v3) is the scarcest part on the board, so
    # DVDD comes from a fixed 1.2 V LDO, as on the OpenSpand card. VREG_VIN (C22) and VREG_AVDD (R28/C39)
    # stay powered: the chip's power-on reset runs from them. Firmware may put the regulator in HIZ.
    LDO = s.place("Regulator_Linear:ME6211C12M5", "U23", "ME6211C12M5G-N", SOT23_5, 250, 60)
    s.label("+3V3", LDO.pin("1")); s.label("GND", LDO.pin("2")); s.label("+3V3", LDO.pin("3"))
    s.nc(LDO.pin("4")); s.label("DVDD", LDO.pin("5"))
    for k, (ref, net, val, fp) in enumerate([("C40", "+3V3", "1u", C0603), ("C20", "DVDD", "4.7u", C0402), ("C22", "+3V3", "4.7u", C0402), ("C21", "DVDD", "100n", C0603), ("C47", "DVDD", "100n", C0603), ("C48", "DVDD", "100n", C0603)]):
        C = s.place("Device:C", ref, val, fp, 265 + 10 * k, 60)
        s.label(net, C.pin("1")); s.label("GND", C.pin("2"))
    s.text("U23 ME6211C12M5G-N: DVDD 1.2 V (v3 runs the core at 1.2 V for 250 MHz). C40 1 uF in, C20 4.7 uF out. VREG_LX open, VREG_FB to GND.", 245, 75, 1.5)
    s.text("C22 at VREG_VIN (0402 as in the design guide). C21/C47/C48: 100 nF at DVDD pins 51, 32, 10.", 245, 78, 1.5)
    R28 = s.place("Device:R", "R28", "33", R0603, 300, 85)
    s.label("+3V3", R28.pin("1")); s.label("VREG_AVDD", R28.pin("2"))
    C39 = s.place("Device:C", "C39", "4.7u", C0402, 315, 85)
    s.label("VREG_AVDD", C39.pin("1")); s.label("GND", C39.pin("2"))
    s.text("R28/C39: 33 R + 4.7 uF filter on VREG_AVDD (design guide R3/C9).", 245, 95, 1.5)
    FL2 = s.place("power:PWR_FLAG", "#FLG08", "PWR_FLAG", "", 330, 85)
    s.label("VREG_AVDD", FL2.pin("1"))

    # ---- IOVDD and analog decoupling: 12 x 100 nF ----------------------------------
    for k in range(9):
        C = s.place("Device:C", f"C{23 + k}", "100n", C0603, 250 + 9 * k, 100)
        s.label("+3V3", C.pin("1")); s.label("GND", C.pin("2"))
    s.text("C23-C31: one per 3.3 V supply pin or adjacent pair (5, 15, 24, 29, 41, 50, 59/60, 68/69, 76); pin 64 has C22.", 245, 115, 1.5)

    # ---- crystal ---------------------------------------------------------------------
    Y1 = s.place("Device:Crystal_GND24", "Y1", "12MHz", "Crystal:Crystal_SMD_3225-4Pin_3.2x2.5mm", 270, 150)
    s.label("XIN", Y1.pin("1")); s.label("XOUT_R", Y1.pin("3")); s.label("GND", Y1.pin("2")); s.label("GND", Y1.pin("4"))
    R20 = s.place("Device:R", "R20", "1k", R0603, 295, 150)
    s.label("XOUT", R20.pin("1")); s.label("XOUT_R", R20.pin("2"))
    C35 = s.place("Device:C", "C35", "15p", C0603, 255, 165)
    s.label("XIN", C35.pin("1")); s.label("GND", C35.pin("2"))
    C36 = s.place("Device:C", "C36", "15p", C0603, 285, 165)
    s.label("XOUT_R", C36.pin("1")); s.label("GND", C36.pin("2"))
    s.text("Y1: 12 MHz, e.g. ABM8-272-T3 (CL 10 pF). C35/C36 15 pF, R20 1 k in series with XOUT.", 245, 180, 1.5)

    # ---- PSRAM on QSPI CS1 (the flash is inside the RP2354B, on CS0) ------------------
    P = s.place("Memory_RAM:APS6404L-3SQRx-SN", "U21", "APS6404L-3SQR-SN", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm", 340, 150)
    # APS6404L SOP-8: 1 CE#, 2 SO/SIO1, 3 SIO2, 4 VSS, 5 SI/SIO0, 6 SCLK, 7 SIO3, 8 VCC (v3's U22).
    # LY68L6400SLIT has the same pinout and package.
    s.glabel("PSRAM_CS", P.pin("1"), IN); s.label("QSPI_SD1", P.pin("2")); s.label("QSPI_SD2", P.pin("3")); s.label("GND", P.pin("4"))
    s.label("QSPI_SD0", P.pin("5")); s.label("QSPI_SCLK", P.pin("6")); s.label("QSPI_SD3", P.pin("7")); s.label("+3V3", P.pin("8"))
    C = s.place("Device:C", "C37", "100n", C0603, 375, 175)
    s.label("+3V3", C.pin("1")); s.label("GND", C.pin("2"))
    R21 = s.place("Device:R", "R21", "10k", R0603, 395, 150)
    s.label("+3V3", R21.pin("1")); s.label("nQSPI_SS", R21.pin("2"))
    R29 = s.place("Device:R", "R29", "10k", R0603, 410, 150)
    s.label("+3V3", R29.pin("1")); s.glabel("PSRAM_CS", R29.pin("2"), IN)
    s.text("U21 PSRAM, 8 MB, QSPI CS1 = GPIO47 (QMI CS1n). R29 holds it deselected until the QMI is set up. C37 at U21.", 320, 225, 1.5)
    s.text("R21: QSPI_SS (the internal flash's CS, and BOOTSEL) pulled up, as on v3.", 320, 228, 1.5)

    # ---- RUN and BOOTSEL -------------------------------------------------------------
    R22 = s.place("Device:R", "R22", "10k", R0603, 250, 210)
    s.label("+3V3", R22.pin("1")); s.label("RUN", R22.pin("2"))
    SW3 = s.place("Switch:SW_Push", "SW3", "RUN", SW_FP, 270, 225)
    s.label("RUN", SW3.pin("1")); s.label("GND", SW3.pin("2"))
    R23 = s.place("Device:R", "R23", "1k", R0603, 250, 245)
    s.label("nQSPI_SS", R23.pin("1")); s.label("BOOTSEL_SW", R23.pin("2"))
    SW4 = s.place("Switch:SW_Push", "SW4", "BOOTSEL", SW_FP, 270, 260)
    s.label("BOOTSEL_SW", SW4.pin("1")); s.label("GND", SW4.pin("2"))

    # ---- USB-C, data only -----------------------------------------------------------
    J1 = s.place("Connector:USB_C_Receptacle_USB2.0_16P", "J1", "USB-C", "Connector_USB:USB_C_Receptacle_HRO_TYPE-C-31-M-12", 40, 60)
    for pin in ("A4", "A9", "B4", "B9"):
        s.glabel("VBUS", J1.pin(pin), OUT)
    for pin in ("A8", "B8"):
        s.nc(J1.pin(pin))
    for pin in ("A1", "A12", "B1", "B12", "SH"):
        s.label("GND", J1.pin(pin))
    s.label("USB_DP_C", J1.pin("A6")); s.label("USB_DP_C", J1.pin("B6"))
    s.label("USB_DM_C", J1.pin("A7")); s.label("USB_DM_C", J1.pin("B7"))
    s.label("CC1", J1.pin("A5")); s.label("CC2", J1.pin("B5"))
    R24 = s.place("Device:R", "R24", "5k1", R0603, 80, 40)
    s.label("CC1", R24.pin("1")); s.label("GND", R24.pin("2"))
    R25 = s.place("Device:R", "R25", "5k1", R0603, 95, 40)
    s.label("CC2", R25.pin("1")); s.label("GND", R25.pin("2"))
    R26 = s.place("Device:R", "R26", "33", R0603, 80, 85)
    s.label("USB_DP_C", R26.pin("1")); s.label("USB_DP", R26.pin("2"))
    R27 = s.place("Device:R", "R27", "33", R0603, 95, 85)
    s.label("USB_DM_C", R27.pin("1")); s.label("USB_DM", R27.pin("2"))
    s.text("J1: USB 2.0. VBUS -> power sheet. SBU unconnected.", 20, 100, 1.5)
    s.text("R24/R25 5.1 k Rd. R26/R27 33 R series (JLC basic; 27 R is not).", 20, 103, 1.5)

    # ---- SWD pads ---------------------------------------------------------------------
    for k, (ref, net) in enumerate([("TP1", "SWCLK"), ("TP2", "SWDIO"), ("TP3", "GND")]):
        T = s.place("Connector:TestPoint", ref, net, TP_FP, 40 + 15 * k, 250)
        s.label(net, T.pin("1"))
    s.text("TP1-TP3: SWD debug pads.", 30, 262, 1.5)
    T = s.place("Connector:TestPoint", "TP4", "GP39", TP_FP, 100, 250)
    s.label("GP39", T.pin("1"))
    s.text("TP4: spare GPIO39, for bench experiments.", 90, 262, 1.5)

    s.write()
    print("wrote mcu.kicad_sch")


if __name__ == "__main__":
    main()

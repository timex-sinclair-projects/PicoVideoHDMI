"""Orderable part numbers for the PicoVideo HDMI BOM (from the Megabank's parts.py).

Keyed by (Value, footprint basename). Each entry: (MPN, LCSC, note).
"basic" in the note means a JLCPCB basic part (no extended-part fee).
Carried over from v3's parts.py where the part is the same; the Megabank's own
parts were looked up with jlc_price.py on 2026-10-18. Re-check stock at order time.
"""

R = "R_0603_1608Metric"
C6 = "C_0603_1608Metric"
T20 = "TSSOP-20_4.4x6.5mm_P0.65mm"

PARTS = {
    # ---- resistors (0603, 1%) ------------------------------------------------
    ("0", R): ("0603WAF0000T5E", "C21189", "basic"),
    ("33", R): ("0603WAF330JT5E", "C23140", "basic"),
    ("1k", R): ("0603WAF1001T5E", "C21190", "basic"),
    ("270", R): ("0603WAF2700T5E", "C22966", "basic"),
    ("1k8", R): ("0603WAF1801T5E", "C4177", "basic"),
    ("2k2", R): ("0603WAF2201T5E", "C4190", "basic"),
    ("5k1", R): ("0603WAF5101T5E", "C23186", "basic"),
    ("10k", R): ("0603WAF1002T5E", "C25804", "basic"),
    ("47k", R): ("0603WAF4702T5E", "C25819", "basic"),
    ("100k", R): ("0603WAF1003T5E", "C25803", "basic"),
    ("1M", R): ("0603WAF1004T5E", "C22935", "basic"),
    # ---- capacitors ----------------------------------------------------------
    ("15p", C6): ("CL10C150JB8NNNC", "C1644", "basic, C0G"),
    ("100n", C6): ("CC0603KRX7R9BB104", "C14663", "basic, X7R 50V"),
    ("1u", C6): ("CL10A105KB8NNNC", "C15849", "basic, X5R 25V"),
    ("4.7u", "C_0402_1005Metric"): ("CL05A475MP5NRNC", "C23733", "basic, X5R 10V, 0402 as in the RP2350 design guide"),
    ("10u", C6): ("CL10A106KP8NNNC", "C19702", "basic, X5R 10V"),
    # ---- semiconductors ------------------------------------------------------
    ("RP2354B", "QFN-80-1EP_10x10mm_P0.4mm_EP3.4x3.4mm"): ("RP2354B", "C39843328", "extended, RP2350B with 2 MB flash inside; 4,718 in stock 2026-12-21"),
    ("APS6404L-3SQR-SN", "SOIC-8_3.9x4.9mm_P1.27mm"): ("APS6404L-3SQR-SN", "C5333729", "extended, AP Memory 64 Mbit QSPI PSRAM; alternate LY68L6400SLIT C261881; 1,346 in stock 2026-12-21"),
    ("TPD12S521DBTR", "TSSOP-38_4.4x9.7mm_P0.5mm"): ("TPD12S521DBTR", "C126920", "extended, TI, active; 474 in stock 2026-12-21 (the TPD12S016PWR, C201665, NRND, had 4,387)"),
    ("74LVC1G02", "SOT-353_SC-70-5"): ("74LVC1G02GW,125", "C353856", "extended, Nexperia (JLCPCB lists TSSOP-5 = SOT-353)"),
    ("AT24C32D-SSHM-T", "SOIC-8_3.9x4.9mm_P1.27mm"): ("AT24C32D-SSHM-T", "C60583", "extended, Microchip 24C32"),
    ("74LVC245APW", T20): ("74LVC245APW,118", "C6082", "extended, Nexperia, as v3"),
    ("TLV1117LV33", "SOT-223-3_TabPin2"): ("TLV1117LV33DCYR", "C15578", "extended, TI, as v3"),
    ("ME6211C12M5G-N", "SOT-23-5"): ("ME6211C12M5G-N", "C236672", "Microne, 1.2 V LDO for DVDD in place of the RP2350's switcher and its Abracon inductor (as on the OpenSpand card)"),
    ("SS34", "D_SMA"): ("SS34", "C8678", "basic, MDD"),
    ("12MHz", "Crystal_SMD_3225-4Pin_3.2x2.5mm"): ("ABM8-272-T3", "C20625731", "extended, Abracon, CL 10 pF, as v3"),
    # ---- electromechanical ---------------------------------------------------
    ("HDMI-019S", "HDMI_A_SOFNG_HDMI-019S"): ("HDMI-019S", "C111617", "extended, SOFNG; alternate BOOMELE HDMI-001 C138388 (check its footprint)"),
    ("USB-C", "USB_C_Receptacle_HRO_TYPE-C-31-M-12"): ("TYPE-C-31-M-12", "C165948", "extended, HRO, as v3"),
    ("RUN", "SW_Push_1P1T_XKB_TS-1187A"): ("TS-1187A-B-A-B", "C318884", "basic, XKB"),
    ("BOOTSEL", "SW_Push_1P1T_XKB_TS-1187A"): ("TS-1187A-B-A-B", "C318884", "basic, XKB"),
}


def lookup(value, footprint):
    """Return (MPN, LCSC, note) or None."""
    fp = footprint.split(":")[-1] if footprint else ""
    return PARTS.get((value, fp))

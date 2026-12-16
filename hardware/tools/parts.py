# SPDX-FileCopyrightText: 2026 The DoorMutex contributors
# SPDX-License-Identifier: CERN-OHL-S-2.0
"""Who makes the bought parts of PCB v1, and where their data sheets are.

design.py says which part sits where; this says what each part is.
export_bom.py puts the two together into bom.csv and the parts table of
hardware/README.md, and fails if a part of the design is missing here.

Every data sheet below can be downloaded without an account or an NDA
(checked on 2026-12-16). LCSC's copy is linked where the maker's own site
does not hand the file to a plain download.
"""

LCSC_PDF = "https://datasheet.lcsc.com/datasheet/pdf/"
UNIROYAL = LCSC_PDF + "0a975aaa49b7c97f38a963127be4a823.pdf"  # one data sheet for the whole series
SAMSUNG = LCSC_PDF + "02336ea48ea44ca18c72517dd3cb7b47.pdf"
# How many characters of the part number name the series, for the table in the README
SERIES = {UNIROYAL: 7, SAMSUNG: 4}


def _r(code, text, pkg="0402", power="62.5 mW"):
    return ("UNI-ROYAL (Uniroyal Electronics)", code, f"Resistor {text}, 1 %, {power}, {pkg}", UNIROYAL)


def _c(code, text):
    return ("Samsung Electro-Mechanics", code, "Capacitor " + text, SAMSUNG)


# LCSC number -> (maker, maker's part number, what it is, data sheet)
PARTS = {
    # ---- chips and the module
    "C42403058": ("Espressif Systems", "ESP32-C6-MINI-1-H8", "Wi-Fi 6 / Bluetooth LE / 802.15.4 module, ESP32-C6, 8 MB flash",
                  "https://documentation.espressif.com/esp32-c6-mini-1_mini-1u_datasheet_en.pdf"),
    "C54313": ("Texas Instruments", "BQ24074RGTR", "Li-ion charger with power path, 1.5 A, QFN-16",
               "https://www.ti.com/lit/ds/symlink/bq24074.pdf"),
    "C2845237": ("Texas Instruments", "TPS63802DLAR", "Buck-boost converter, 2 A, VSON-10",
                 "https://www.ti.com/lit/ds/symlink/tps63802.pdf"),
    "C2862542": ("Texas Instruments", "TPS3840DL30DBVR", "Voltage supervisor 3.0 V, open drain, SOT-23-5",
                 "https://www.ti.com/lit/ds/symlink/tps3840.pdf"),
    "C2976422": ("Analog Devices (Maxim Integrated)", "MAX17055ETB+T", "Fuel gauge, ModelGauge m5, I2C, TDFN-10",
                 LCSC_PDF + "0e1551708a36cdaa1d4d5b35a7160834.pdf"),
    "C1850416": ("Vishay", "VEML7700-TT", "Ambient light sensor, I2C, top view",
                 "https://www.vishay.com/docs/84286/veml7700.pdf"),
    "C7519": ("STMicroelectronics", "USBLC6-2SC6", "ESD protection for USB, SOT-23-6",
              "https://www.st.com/resource/en/datasheet/usblc6-2.pdf"),
    "C351410": ("PUOLOP", "DW01A", "Li-ion cell protection IC, SOT-23-6", LCSC_PDF + "0d2b2b5e8d1207bf276387cb4ff3a495.pdf"),
    # ---- transistors
    "C908265": ("FUXINSEMI", "FS8205A", "Dual N-MOSFET, 20 V, 6 A, SOT-23-6", LCSC_PDF + "5d5d336ed528176185784e3faf8fb551.pdf"),
    "C110499": ("Diodes Incorporated", "DMP2035U-7", "P-MOSFET, 20 V, 3.6 A, SOT-23",
                "https://www.diodes.com/assets/Datasheets/DMP2035U.pdf"),
    "C20917": ("Alpha & Omega Semiconductor", "AO3400A", "N-MOSFET, 30 V, SOT-23",
               "https://www.aosmd.com/sites/default/files/res/datasheets/AO3400A.pdf"),
    # ---- LEDs
    "C7371909": ("XINGLIGHT", "XL-2012SURC-FJ", "LED red, 0805", LCSC_PDF + "192b0b5c0de65125b9f4e65a9ebfaf4e.pdf"),
    "C7371908": ("XINGLIGHT", "XL-2012UYC-FJ", "LED yellow 590 nm, 0805", LCSC_PDF + "3a30e7e94569d323096555809f9da113.pdf"),
    "C965815": ("XINGLIGHT", "XL-2012UGC", "LED green 525 nm, 0805", LCSC_PDF + "c36224d885f0a08ab7b1e3461390327f.pdf"),
    # ---- connectors, switches, cell holder
    "C165948": ("HRO (Korean Hroparts Elec)", "TYPE-C-31-M-12", "USB-C socket, 16 pins, surface mount",
                LCSC_PDF + "9e56b777c022540fcce7c7f67825f55e.pdf"),
    "C157915": ("JST", "S8B-PH-K-S(LF)(SN)", "PH socket, 8 pins, 2 mm pitch, right angle, through hole",
                "https://www.jst-mfg.com/product/pdf/eng/ePH.pdf"),
    "C5249310": ("Keystone Electronics", "1042", "Holder for one 18650 cell, surface mount",
                 "https://www.keyelco.com/userAssets/file/M65p27.pdf"),
    "C318884": ("XKB Connection", "TS-1187A-B-A-B", "Tactile switch, 5.1 x 5.1 mm", LCSC_PDF + "56c8799ae5193945a16a1ffbe378246a.pdf"),
    "C110293": ("Alps Alpine", "SKRTLAE010", "Tactile switch, side actuated, 4.5 x 3.4 mm",
                LCSC_PDF + "776a4001117146b9aca9bcb4d41038c0.pdf"),
    "C5199798": ("Ronghe", "RH-5015", "Test point, wire loop, surface mount", LCSC_PDF + "d63735b2adfdf4f090f7478bd4d64424.pdf"),
    # ---- protection, coil, sense resistor, NTC
    "C207074": ("Littelfuse", "1812L200THPR", "Resettable fuse (PTC), 2 A hold, 8 V, 1812", LCSC_PDF + "f489f06aaead3504c46a5f46e8004a19.pdf"),
    "C668312": ("Murata", "DFE201612E-R47M=P2", "Inductor 0.47 µH, 4.5 A, 26 mΩ, 0806", LCSC_PDF + "b8f89bf2cd49b99b92d10b430994df40.pdf"),
    "C163095": ("TA-I Technology", "RLM10FTSMR020", "Current sense resistor 20 mΩ, 1 %, 0.5 W, 0805",
                LCSC_PDF + "acff2518ed819dea7b577c5af8f9d88c.pdf"),
    "C13564": ("Murata", "NCP18XH103F03RB", "NTC thermistor 10 kΩ, 0603", LCSC_PDF + "d3311229bbd8423e9b8e18a78c95060b.pdf"),
    # ---- chip resistors
    "C25076": _r("0402WGF1000TCE", "100 Ω"),
    "C25082": _r("0402WGF1500TCE", "150 Ω"),
    "C474137": _r("0402WGF8870TCE", "887 Ω"),
    "C11702": _r("0402WGF1001TCE", "1 kΩ"),
    "C25860": _r("0402WGF1101TCE", "1.1 kΩ"),
    "C25900": _r("0402WGF4701TCE", "4.7 kΩ"),
    "C25905": _r("0402WGF5101TCE", "5.1 kΩ"),
    "C25744": _r("0402WGF1002TCE", "10 kΩ"),
    "C25792": _r("0402WGF4702TCE", "47 kΩ"),
    "C4147": _r("0402WGF9102TCE", "91 kΩ"),
    "C25741": _r("0402WGF1003TCE", "100 kΩ"),
    "C64042": _r("0402WGF5113TCE", "511 kΩ"),
    "C26083": _r("0402WGF1004TCE", "1 MΩ"),
    "C17888": _r("1206W4F0000T5E", "0 Ω", "1206", "250 mW"),
    # ---- ceramic capacitors
    "C32949": _c("CL05C100JB5NNNC", "10 pF, 5 %, 50 V, C0G, 0402"),
    "C1525": _c("CL05B104KO5NNNC", "100 nF, 10 %, 16 V, X7R, 0402"),
    "C47339": _c("CL05A474KP5NNNC", "470 nF, 10 %, 10 V, X5R, 0402"),
    "C52923": _c("CL05A105KA5NQNC", "1 µF, 10 %, 25 V, X5R, 0402"),
    "C19702": _c("CL10A106KP8NNNC", "10 µF, 10 %, 10 V, X5R, 0603"),
    "C59461": _c("CL10A226MQ8NRNC", "22 µF, 20 %, 6.3 V, X5R, 0603"),
    "C16780": _c("CL21A476MQYNNNE", "47 µF, 20 %, 6.3 V, X5R, 0805"),
}

# Places on the board without a part chosen: reference -> what would go there
GENERIC = {
    "J3": "Pin header, 2 pins, 2.54 mm – to measure the cell's current",
    "Y1": "Crystal 32.768 kHz, 3.2 x 1.5 mm",
}

# What a light needs besides the board: (quantity, what, maker, maker's part number, data sheet or maker's page)
OFF_BOARD = [
    (1, "E-paper module 1.54 inch, 200 x 200, black/white, SSD1681, with its 8-pin PH2.0 socket",
     "Waveshare", "1.54inch e-Paper Module (V2)", "https://www.waveshare.com/wiki/1.54inch_e-Paper_Module_Manual"),
    (1, "Cable PH2.0, 8 pins, a socket on both ends, wired 1:1, about 10 cm", "", "", ""),
    (1, "Lithium-ion cell 18650, new, from a known maker", "", "", ""),
]

#!/usr/bin/env python3
"""Erzeugt Netzliste, Stueckliste und Verdrahtungstabellen der Musikbox-Traegerplatine.

Eine Quelle fuer alles: Bauteile und Netze stehen unten in PARTS und NETS.
Ausgabe (relativ zu hardware/):
  kicad/musikbox-traeger.net      KiCad-Netzliste (Import im Leiterplatten-Editor)
  kicad/Musikbox.pretty/...       Footprints fuer ESP32-S3-DevKitC-1, ESP32-DevKitC V4 und die Modulplaetze
  kicad/fp-lib-table              bindet Musikbox.pretty ins Projekt ein
  stueckliste.csv                 Bauteile der Traegerplatine plus externe Module
  verdrahtung.csv                 Steckverbinder: Pin -> Signal -> Gegenstelle

Aufruf: python3 hardware/tools/gen_netlist.py
"""
import csv
import os
import uuid
from datetime import date

HERE = os.path.dirname(os.path.abspath(__file__))
HW = os.path.dirname(HERE)
KICAD = os.path.join(HW, "kicad")
NS = uuid.UUID("6f1d2c1e-3b0a-4c39-9a51-6d8a3e2b7c10")  # feste UUIDs: Re-Import bleibt stabil

FP_DEVKIT = "Musikbox:ESP32-S3-DevKitC-1_Socket"
FP_DEVKIT32 = "Musikbox:ESP32-DevKitC-V4_Socket"

# Modulplaetze: Modul klebt (Schaumklebeband) im Umriss, kurze Draehte zu den beschrifteten Loetpads daneben.
# So passt jede Variante (Masse und Pad-Lage der Module schwanken je nach Haendler).
# Name -> (Koerper Breite, Hoehe in mm, Pads links von oben, Pads rechts von oben, Beschriftung)
PAD_MODULES = {
    "Modul_TP5000": (26.0, 18.0, ["IN+", "IN-"], ["B+", "B-"], "U7 LADER TP5000 3,6V"),
    "Modul_Schutz_1S": (30.0, 10.0, ["B+", "B-"], ["P+", "P-"], "U8 SCHUTZ 1S LiFePO4"),
    "Modul_PCM5102": (33.0, 24.0, ["VIN", "GND", "LCK", "DIN", "BCK", "SCK"], ["L", "G", "R"], "U9 DAC PCM5102A"),
}
FP_R = "Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal"
FP_RV = "Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P2.54mm_Vertical"   # stehend, wo der Platz knapp ist
FP_C = "Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P5.00mm"
FP_CP8 = "Capacitor_THT:CP_Radial_D8.0mm_P3.50mm"
FP_CP63 = "Capacitor_THT:CP_Radial_D6.3mm_P2.50mm"
def sock(n): return f"Connector_PinSocket_2.54mm:PinSocket_1x{n:02d}_P2.54mm_Vertical"
def hdr(n): return f"Connector_PinHeader_2.54mm:PinHeader_1x{n:02d}_P2.54mm_Vertical"
def hdr2(n): return f"Connector_PinHeader_2.54mm:PinHeader_2x{n:02d}_P2.54mm_Vertical"
def xh(n): return f"Connector_JST:JST_XH_B{n}B-XH-A_1x{n:02d}_P2.50mm_Vertical"

# Ref, Wert, Footprint, Beschreibung, Bezug/Hinweis
PARTS = [
    ("U1", "ESP32-S3-DevKitC-1 N16R8", FP_DEVKIT, "Mikrocontroller-Board, auf 2x Buchsenleiste 1x22 (Reihenabstand 22,86 mm laut Espressif-DXF v1.1)", "Waveshare ESP32-S3-DEV-KIT-N16R8 oder DevKitC-1-Nachbau mit WROOM-1-N16R8"),
    ("U2", "Pololu S7V8F3", sock(4), "Abwaerts-/Aufwaertswandler 3,3 V, 1 A (Pinfolge SHDN VIN GND VOUT, vor dem Bestellen am Modul pruefen)", "Pololu #2122"),
    ("U3", "Pololu U1V11F5", sock(4), "Aufwaertswandler 5 V mit echter Abschaltung (Bauteile oben: SHDN VIN GND VOUT)", "Pololu #2562"),
    ("U4", "MAX98357A Breakout", sock(7), "I2S-Verstaerker 3 W (Bauteile oben: LRC BCLK DIN GAIN SD GND VIN)", "Adafruit #3006"),
    ("U5", "74AHCT125", "Package_DIP:DIP-14_W7.62mm", "Pegelwandler 3,3 V -> 5 V fuer LED-Daten (DIP, gerne im Sockel)", "SN74AHCT125N"),
    ("U6", "ESP32-DevKitC V4", FP_DEVKIT32, "Bluetooth-Koprozessor fuer Kopfhoerer (A2DP), auf 2x Buchsenleiste 1x19 (Reihenabstand 25,4 mm pruefen)", "ESP32-DevKitC V4 mit WROOM-32E (nicht WROVER), eigene Firmware bt_bridge/"),
    ("U7", "TP5000", "Musikbox:Modul_TP5000", "Lademodul LiFePO4 (auf 3,6 V stellen), auf Modulplatz geklebt, 4 Draehte", "TP5000-Modul, 1 A"),
    ("U8", "Schutz 1S LiFePO4", "Musikbox:Modul_Schutz_1S", "Schutzplatine 1S LiFePO4 (>= 3 A), auf Modulplatz geklebt, 4 Draehte", "z. B. HY2112-Platine"),
    ("U9", "PCM5102A", "Musikbox:Modul_PCM5102", "I2S-DAC fuer die Kopfhoererbuchse, auf Modulplatz geklebt, 9 Draehte", "GY-PCM5102, Loetbruecke XSMT (H3L) auf H"),
    ("J1", "AKKU", xh(2), "Akkuzelle LiFePO4 26650: 1 = Plus, 2 = Minus (geht an die Schutzplatine U8)", "JST-XH 2-pol."),
    ("J2", "SCHALTER", hdr(2), "Ein/Aus-Schalter (oder Jumper) zwischen Akku und Box", "Schiebe-/Kippschalter >= 2 A"),
    ("J3", "RFID", "Connector_IDC:IDC-Header_2x05_P2.54mm_Vertical", "PN5180 ueber Flachbandkabel", "Wannenstecker 2x5"),
    ("J4", "SD", xh(5), "microSD-Breakout (SDIO, 3 V)", "Adafruit #4682"),
    ("J5", "LED", xh(3), "WS2812-Ring", "24 LEDs"),
    ("J6", "TASTEN", xh(4), "Play / Vor / Zurueck gegen GND", "3 Taster"),
    ("J7", "DREHGEBER", xh(3), "EC11: A, C (GND), B", "EC11"),
    ("J8", "KLINKE", xh(4), "3,5-mm-Einbaubuchse (Vorderwand): Spitze L, Ring R, Schaft GND, Schaltkontakt", "Stereo-Einbaubuchse mit isoliertem Schaltkontakt"),
    ("J9", "USB-5V", xh(2), "5 V von der USB-C-Buchse an der Rueckwand zum Lader: 1 = VBUS, 2 = GND", "USB-C-Breakout mit 5,1-kOhm-CC-Widerstaenden"),
    ("JP1", "RFID-3V3", hdr(2), "Jumper: 3,3 V zum PN5180 (offen bei Modulen mit eigenem 3,3-V-Regler)", "Jumper gesteckt"),
    ("JP2", "GAIN-12dB", hdr(2), "Jumper: GAIN an GND = 12 dB (offen = 9 dB)", "offen"),
    ("JP3", "BT-5V", hdr(2), "Jumper: 5 V zum Bluetooth-Modul; ziehen, wenn U6 ueber seinen USB-Anschluss geflasht wird", "Jumper gesteckt"),
    ("J10", "PROG-S3", hdr2(3), "Debug/Flash S3, ESP-Prog-Belegung: EN 3V3 / TXD0 GND / RXD0 IO0", "Stiftleiste 2x3"),
    ("J11", "PROG-BT", hdr2(3), "Debug/Flash Bluetooth-Modul U6, ESP-Prog-Belegung: EN 3V3 / TXD0 GND / RXD0 IO0", "Stiftleiste 2x3"),
    ("J12", "SIGNALE", hdr(8), "Logikanalysator: BCLK LRCK DOUT BT_TX BT_RX HP_DET AMP_EN GND", "Stiftleiste 1x8"),
    ("R1", "470k", FP_RV, "Akku-Teiler oben", "1 %"),
    ("R2", "470k", FP_RV, "Akku-Teiler unten", "1 %"),
    ("R3", "4k7", FP_RV, "Pull-down 5-V-Freigabe (haelt U3 beim Start aus)", ""),
    ("R4", "330", FP_R, "Serienwiderstand LED-Daten", ""),
    ("R5", "33", FP_RV, "Serienwiderstand SD-Takt", ""),
    ("R6", "10k", FP_RV, "Pull-up SD CMD", ""),
    ("R7", "10k", FP_RV, "Pull-up SD D0", ""),
    ("R8", "10k", FP_R, "Pull-up Taste Play", ""),
    ("R9", "10k", FP_R, "Pull-up Taste Vor", ""),
    ("R10", "10k", FP_R, "Pull-up Taste Zurueck", ""),
    ("R11", "10k", FP_R, "Pull-up Drehgeber A", ""),
    ("R12", "10k", FP_R, "Pull-up Drehgeber B", ""),
    ("R13", "0", FP_R, "Kopfhoerer links: Bruecke (das GY-PCM5102 hat schon 470 Ohm in Serie); leiser: bis 100 Ohm", "0 Ohm oder Draht"),
    ("R14", "0", FP_R, "Kopfhoerer rechts: Bruecke (das GY-PCM5102 hat schon 470 Ohm in Serie); leiser: bis 100 Ohm", "0 Ohm oder Draht"),
    ("R15", "33", FP_RV, "I2S BCLK: Serienwiderstand am S3 (daempft Ueberschwinger auf dem langen Bus)", "1 %"),
    ("R16", "33", FP_RV, "I2S LRCK: Serienwiderstand am S3", "1 %"),
    ("R17", "33", FP_RV, "I2S DOUT: Serienwiderstand am S3", "1 %"),
    ("R18", "2k2", FP_RV, "Serienwiderstand SD_MODE MAX98357A (Datenblatt: noetig, wenn VDD < 3 V und GPIO 3,3 V)", "1 %"),
    ("R19", "1k", FP_R, "Schutzwiderstand Kopfhoerer-Erkennung (ESD von der Buchse)", "1 %"),
    ("R20", "1k", FP_RV, "Serienwiderstand BT_EN: USB-Auto-Reset von U6 kann GPIO48 ueberstimmen", "1 %"),
    ("R21", "1k", FP_RV, "Serienwiderstand BT_TX: kein Rueckspeisen ins ausgeschaltete U6", "1 %"),
    ("R22", "1k", FP_RV, "Serienwiderstand BT_RX: kein Rueckspeisen ins S3", "1 %"),
    ("C1", "470u 10V", FP_CP8, "Pufferelko Akkuschiene (Verstaerker)", "Low-ESR"),
    ("C2", "10u", FP_C, "Akkuschiene keramisch", "X5R/X7R, 10 V"),
    ("C3", "100u 10V", FP_CP63, "Puffer 5-V-Schiene (LED-Ring, PN5180)", ""),
    ("C4", "100n", FP_C, "5-V-Schiene / U5", ""),
    ("C5", "10u", FP_C, "3,3-V-Schiene", "X5R/X7R, 10 V"),
    ("C6", "100n", FP_C, "3,3-V-Schiene", ""),
    ("C7", "100n", FP_C, "Akku-Messung (ADC-Puffer)", ""),
    ("C8", "10n", FP_C, "Entprellung Play", ""),
    ("C9", "10n", FP_C, "Entprellung Vor", ""),
    ("C10", "10n", FP_C, "Entprellung Zurueck", ""),
    ("C11", "10n", FP_C, "Entprellung Drehgeber A", ""),
    ("C12", "10n", FP_C, "Entprellung Drehgeber B", ""),
    ("C13", "10u", FP_C, "5-V-Eingang Bluetooth-Modul", "X5R/X7R, 10 V"),
    ("C14", "10u", FP_C, "5-V-Eingang Kopfhoerer-DAC (entkoppelt LED-/RFID-Ripple)", "X5R/X7R, 10 V"),
    ("C15", "100n", FP_C, "3,3-V-Stuetzkondensator am SD-Stecker (SDIO 40 MHz)", ""),
    ("C16", "100n", FP_C, "VIN Verstaerker U4 (direkt am Pin)", ""),
    ("C17", "10u", FP_C, "3,3 V an der SD-Karte (J4), zusaetzlich zu C15", "X5R/X7R, 10 V"),
    ("C18", "10u", FP_C, "5 V am RFID-Stecker J3 (Sendepulse des PN5180)", "X5R/X7R, 10 V"),
    ("TP1", "VSYS", hdr(1), "Messpunkt Akkuschiene", ""),
    ("TP2", "+3V3", hdr(1), "Messpunkt 3,3 V", ""),
    ("TP3", "+5V", hdr(1), "Messpunkt 5 V (geschaltet)", ""),
    ("TP4", "GND", hdr(1), "Messpunkt Masse", ""),
    ("H1", "M3", "MountingHole:MountingHole_3.2mm_M3_Pad", "Befestigung, durchkontaktiert auf GND", ""),
    ("H2", "M3", "MountingHole:MountingHole_3.2mm_M3_Pad", "Befestigung, durchkontaktiert auf GND", ""),
    ("H3", "M3", "MountingHole:MountingHole_3.2mm_M3_Pad", "Befestigung, durchkontaktiert auf GND", ""),
    ("H4", "M3", "MountingHole:MountingHole_3.2mm_M3_Pad", "Befestigung, durchkontaktiert auf GND", ""),
]

# ESP32-DevKitC V4 (Espressif), Draufsicht, Antenne oben. GND-Pins durchnummeriert, damit die Namen eindeutig sind.
# 3V3 bleibt offen: das Modul erzeugt seine 3,3 V selbst aus 5V (+5V_SW, im Tiefschlaf aus).
DEVKIT32_L = ["3V3", "EN", "36", "39", "34", "35", "32", "33", "25", "26", "27", "14", "12", "GND", "13",
              "SD2", "SD3", "CMD", "5V"]
DEVKIT32_R = ["GND2", "23", "22", "TX", "RX", "21", "GND3", "19", "18", "5", "17", "16", "4", "0", "2", "15",
              "SD1", "SD0", "CLK"]
DEVKIT32_PINS = DEVKIT32_L + DEVKIT32_R

# DevKit: Pad 1-22 = J1 Pin 1-22, Pad 23-44 = J3 Pin 1-22 (Espressif-Nummerierung)
def j1(p): return ("U1", str(p))
def j3(p): return ("U1", str(22 + p))
# ESP32-DevKitC V4: Pad 1-19 = linke Leiste (3V3 ... 5V), Pad 20-38 = rechte Leiste (GND ... CLK)
def bt(name): return ("U6", str(DEVKIT32_PINS.index(name) + 1))

NETS = {
    "GND": [j1(22), j3(1), j3(21), j3(22), ("U2", "3"), ("U3", "3"), ("U4", "6"), ("U5", "7"), ("U5", "1"),
            ("U5", "5"), ("U5", "9"), ("U5", "12"), ("J3", "2"), ("J3", "4"), ("J4", "2"),
            ("J5", "3"), ("J6", "4"), ("J7", "2"), bt("GND"), bt("GND2"), bt("GND3"), ("C13", "2"),
            ("C14", "2"), ("C15", "2"),
            ("JP2", "2"), ("R2", "2"), ("R3", "2"), ("C1", "2"), ("C2", "2"), ("C3", "2"), ("C4", "2"),
            ("C5", "2"), ("C6", "2"), ("C7", "2"), ("C8", "2"), ("C9", "2"), ("C10", "2"), ("C11", "2"),
            ("C12", "2"), ("TP4", "1"), ("J8", "3"), ("J9", "2"),
            ("C16", "2"), ("C17", "2"), ("C18", "2"), ("J10", "4"), ("J11", "4"), ("J12", "8"),
            ("U7", "2"), ("U7", "4"), ("U8", "4"), ("U9", "2"), ("U9", "6"), ("U9", "8"),   # GND = P- der Schutzplatine
            ("H1", "1"), ("H2", "1"), ("H3", "1"), ("H4", "1")],   # Befestigung durchkontaktiert (JLCPCB-DFM: kein NPTH ohne Pad)
    # Akku: Zelle (J1) -> Schutzplatine U8 (B+/B-) -> P+/P-. P- ist die Masse der Box. Der Lader U7 haengt an P+/P-,
    # vor dem Schalter J2: Laden geht auch bei ausgeschalteter Box. USB-C (Rueckwand) liefert 5 V an J9.
    "BAT_P": [("J1", "1"), ("U8", "1")],
    "BAT_N": [("J1", "2"), ("U8", "2")],
    "VBAT_IN": [("U8", "3"), ("U7", "3"), ("J2", "1")],
    "USB_5V": [("J9", "1"), ("U7", "1")],
    "VSYS": [("J2", "2"), ("U2", "1"), ("U2", "2"), ("U3", "2"), ("U4", "7"), ("R1", "1"), ("C1", "1"), ("C16", "1"),
             ("C2", "1"), ("TP1", "1")],
    "+3V3": [j1(1), j1(2), ("U2", "4"), ("J4", "1"), ("C15", "1"), ("C17", "1"), ("J10", "2"), ("JP1", "1"), ("R6", "1"), ("R7", "1"), ("R8", "1"),
             ("R9", "1"), ("R10", "1"), ("R11", "1"), ("R12", "1"), ("C5", "1"), ("C6", "1"),
             ("TP2", "1")],
    "+3V3_RFID": [("JP1", "2"), ("J3", "3")],
    "+5V_SW": [("U3", "4"), ("J3", "1"), ("J5", "1"), ("JP3", "1"), ("C18", "1"), ("U9", "1"), ("C14", "1"), ("U5", "14"), ("U5", "4"), ("U5", "10"),
               ("U5", "13"), ("C3", "1"), ("C4", "1"), ("TP3", "1")],
    "PWR5V_EN": [j3(6), ("U3", "1"), ("R3", "1")],
    "BAT_SENSE": [j3(4), ("R1", "2"), ("R2", "1"), ("C7", "1")],
    # I2S geht parallel an Verstaerker, Bluetooth-Modul (dort I2S-Slave-Eingang) und DAC fuer die Klinke
    # 33 Ohm direkt am S3, danach der Bus zu Verstaerker, Bluetooth-Modul und DAC
    "I2S_BCLK_MCU": [j1(4), ("R15", "1")],
    "I2S_LRCK_MCU": [j1(5), ("R16", "1")],
    "I2S_DOUT_MCU": [j1(6), ("R17", "1")],
    "I2S_BCLK": [("R15", "2"), ("U4", "2"), bt("26"), ("U9", "5"), ("J12", "1")],
    "I2S_LRCK": [("R16", "2"), ("U4", "1"), bt("25"), ("U9", "3"), ("J12", "2")],
    "I2S_DOUT": [("R17", "2"), ("U4", "3"), bt("33"), ("U9", "4"), ("J12", "3")],
    "AMP_EN": [j1(7), ("R18", "1"), ("J12", "7")],
    "AMP_SD": [("R18", "2"), ("U4", "5")],
    "BT_5V": [("JP3", "2"), bt("5V"), ("C13", "1")],
    "AMP_GAIN": [("U4", "4"), ("JP2", "1")],
    "ENC_A": [j1(8), ("J7", "1"), ("R11", "2"), ("C11", "1")],
    "ENC_B": [j1(9), ("J7", "3"), ("R12", "2"), ("C12", "1")],
    "BTN_NEXT": [j1(10), ("J6", "2"), ("R9", "2"), ("C9", "1")],
    "BTN_PREV": [j1(11), ("J6", "3"), ("R10", "2"), ("C10", "1")],
    "BTN_PLAY": [j1(20), ("J6", "1"), ("R8", "2"), ("C8", "1")],
    "RFID_RST": [j1(12), ("J3", "10")],
    "RFID_BUSY": [j1(15), ("J3", "9")],
    "RFID_NSS": [j1(16), ("J3", "8")],
    "RFID_MOSI": [j1(17), ("J3", "6")],
    "RFID_SCK": [j1(18), ("J3", "5")],
    "RFID_MISO": [j1(19), ("J3", "7")],
    "SD_CLK": [j3(9), ("R5", "1")],
    "SD_CLK_R": [("R5", "2"), ("J4", "3")],
    "SD_CMD": [j3(7), ("J4", "4"), ("R6", "2")],
    "SD_D0": [j3(8), ("J4", "5"), ("R7", "2")],
    # Bluetooth-Modul: UART (S3 GPIO47 -> ESP32 IO18, ESP32 IO19 -> S3 GPIO2), Reset ueber EN (S3 GPIO48)
    "BT_TX_MCU": [j3(17), ("R21", "1")],
    "BT_TX": [("R21", "2"), bt("18"), ("J12", "4")],
    "BT_RX_MCU": [j3(5), ("R22", "1")],
    "BT_RX": [("R22", "2"), bt("19"), ("J12", "5")],
    "BT_EN_MCU": [j3(16), ("R20", "1")],
    "BT_EN": [("R20", "2"), bt("EN"), ("J11", "1")],
    # Debug-Stecker (ESP-Prog: 1 EN, 2 VDD, 3 TXD0, 4 GND, 5 RXD0, 6 IO0)
    "S3_EN": [j1(3), ("J10", "1")],
    "S3_TXD0": [j3(2), ("J10", "3")],
    "S3_RXD0": [j3(3), ("J10", "5")],
    "S3_IO0": [j3(14), ("J10", "6")],
    "BT_3V3": [bt("3V3"), ("J11", "2")],
    "BT_TXD0": [bt("TX"), ("J11", "3")],
    "BT_RXD0": [bt("RX"), ("J11", "5")],
    "BT_IO0": [bt("0"), ("J11", "6")],
    # Kopfhoererbuchse: DAC -> 220 Ohm -> Buchse. Schaltkontakt gegen GND, interner Pull-up (GPIO3):
    # ohne Stecker geschlossen (low), mit Stecker offen (high). Kein externer Pull-up -> kein Ruhestrom im Tiefschlaf
    "HP_DET": [j1(13), ("R19", "1"), ("J12", "6")],
    "HP_DET_J": [("R19", "2"), ("J8", "4")],
    "DAC_L": [("U9", "7"), ("R13", "1")],
    "DAC_R": [("U9", "9"), ("R14", "1")],
    "HP_L": [("R13", "2"), ("J8", "1")],
    "HP_R": [("R14", "2"), ("J8", "2")],
    "LED_DATA_3V3": [j3(18), ("U5", "2")],
    "LED_DATA_5V": [("U5", "3"), ("R4", "1")],
    "LED_DIN": [("R4", "2"), ("J5", "2")],
}

# Bewusst offene Pads (fuer die Pruefung unten)
UNCONNECTED = {("U1", str(p)) for p in (14, 21)} | {j3(p) for p in (10, 11, 12, 13, 15, 19, 20)} \
    | {("U5", "6"), ("U5", "8"), ("U5", "11")}     | {bt(n) for n in DEVKIT32_PINS if n not in ("EN", "5V", "GND", "GND2", "GND3", "25", "26", "33", "18", "19", "3V3", "TX", "RX", "0")}

PAD_COUNT = {}
for ref, val, fp, *_ in PARTS:
    name = fp.split(":")[1]
    if ref == "U1": n = 44
    elif ref == "U6": n = 38
    elif name in PAD_MODULES: n = len(PAD_MODULES[name][2]) + len(PAD_MODULES[name][3])
    elif name.startswith("MountingHole"): n = 1
    elif "DIP-14" in name: n = 14
    elif "2x05" in name: n = 10
    elif "2x03" in name: n = 6
    elif name.startswith(("R_", "C_", "CP_")): n = 2
    else: n = int(name.split("_1x")[1][:2])
    PAD_COUNT[ref] = n


def check():
    refs = {p[0] for p in PARTS}
    used = {}
    for net, nodes in NETS.items():
        assert len(nodes) >= 2, f"Netz {net} hat nur {len(nodes)} Anschluss"
        for ref, pin in nodes:
            assert ref in refs, f"{net}: unbekanntes Bauteil {ref}"
            assert 1 <= int(pin) <= PAD_COUNT[ref], f"{net}: {ref} hat kein Pad {pin}"
            assert (ref, pin) not in used, f"{ref}.{pin} in {used.get((ref, pin))} und {net}"
            used[(ref, pin)] = net
    for ref, n in PAD_COUNT.items():
        for p in range(1, n + 1):
            key = (ref, str(p))
            if key not in used and key not in UNCONNECTED:
                raise AssertionError(f"{ref}.{p} ist weder verbunden noch als offen markiert")
    return used


def q(s): return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'


def write_netlist(path):
    out = ['(export (version "E")',
           '  (design',
           f'    (source "musikbox-traeger (erzeugt von gen_netlist.py)")',
           f'    (date {q(date.today().isoformat())})',
           '    (tool "gen_netlist.py")',
           '    (sheet (number "1") (name "/") (tstamps "/")',
           '      (title_block (title "Musikbox Traegerplatine") (company "") (rev "1.0") (date "") (source "")',
           '        (comment (number "1") (value "Module: ESP32-S3-DevKitC-1, ESP32-DevKitC V4, Pololu S7V8F3/U1V11F5, MAX98357A, PCM5102A")))))',
           '  (components']
    for ref, val, fp, descr, note in PARTS:
        ts = uuid.uuid5(NS, ref)
        out += [f'    (comp (ref {q(ref)})',
                f'      (value {q(val)})',
                f'      (footprint {q(fp)})',
                f'      (description {q(descr)})',
                f'      (fields (field (name "Bezug") {q(note)}))',
                f'      (libsource (lib "musikbox") (part {q(ref.rstrip("0123456789"))}) (description {q(descr)}))',
                '      (sheetpath (names "/") (tstamps "/"))',
                f'      (tstamps {q(str(ts))}))']
    out += ['  )', '  (nets']
    for code, (net, nodes) in enumerate(NETS.items(), start=1):
        out.append(f'    (net (code {q(str(code))}) (name {q(net)})')
        for ref, pin in nodes:
            out.append(f'      (node (ref {q(ref)}) (pin {q(pin)}))')
        out.append('    )')
    out += ['  )', ')']
    with open(path, "w", encoding="utf-8") as f:
        f.write("\n".join(out) + "\n")


DEVKIT_J1 = ["3V3", "3V3", "RST", "4", "5", "6", "7", "15", "16", "17", "18", "8", "3", "46", "9", "10",
             "11", "12", "13", "14", "5V", "G"]
DEVKIT_J3 = ["G", "TX", "RX", "1", "2", "42", "41", "40", "39", "38", "37", "36", "35", "0", "45", "48",
             "47", "21", "20", "19", "G", "G"]


def write_devkit_fp(path):
    # Espressif-DXF ESP32-S3-DevKitC-1 v1.1 (2022-04-29): Board 25,40 mm breit, Pins 1,27 mm vom Rand -> Reihen 22,86 mm
    pitch, row = 2.54, 22.86
    mid = row / 2
    def f(x): return f"{x:.2f}"
    lines = ['(footprint "ESP32-S3-DevKitC-1_Socket"', '  (version 20221018) (generator "gen_netlist.py")',
             '  (layer "F.Cu")',
             '  (descr "ESP32-S3-DevKitC-1 auf zwei Buchsenleisten 1x22, Reihenabstand 22,86 mm (Espressif-DXF v1.1). Pad 1-22 = J1, Pad 23-44 = J3. Antenne zeigt nach oben (Pin 1).")',
             '  (tags "ESP32-S3 DevKitC")', '  (attr through_hole)',
             f'  (fp_text reference "REF**" (at {f(mid)} 52.5) (layer "F.SilkS") (effects (font (size 1 1) (thickness 0.2))))',
             f'  (fp_text value "ESP32-S3-DevKitC-1" (at {f(mid)} 60.5) (layer "F.Fab") (effects (font (size 1 1) (thickness 0.15))))',
             f'  (fp_text user "ANTENNE" (at {f(mid)} -4.5) (layer "F.Fab") (effects (font (size 1 1) (thickness 0.15))))',
             f'  (fp_text user "USB" (at {f(mid)} 56.5) (layer "F.SilkS") (effects (font (size 1 1) (thickness 0.2))))',
             # Umriss Board 25,4 x 62,7 mm (Fab), Bestueckungsrahmen der Leisten (Silk)
             f'  (fp_rect (start -1.27 -6.5) (end {f(row + 1.27)} 56.24) (stroke (width 0.1) (type solid)) (fill none) (layer "F.Fab"))',
             # Sperrflaeche nur fuer die Buchsenleisten: zwischen den Reihen liegen flache THT-Teile unter dem Modul
             '  (fp_rect (start -1.8 -1.8) (end 1.8 55.14) (stroke (width 0.05) (type solid)) (fill none) (layer "F.CrtYd"))',
             f'  (fp_rect (start {f(row - 1.8)} -1.8) (end {f(row + 1.8)} 55.14) (stroke (width 0.05) (type solid)) (fill none) (layer "F.CrtYd"))',
             '  (fp_rect (start -1.4 -1.4) (end 1.4 54.74) (stroke (width 0.2) (type solid)) (fill none) (layer "F.SilkS"))',
             f'  (fp_rect (start {f(row - 1.4)} -1.4) (end {f(row + 1.4)} 54.74) (stroke (width 0.2) (type solid)) (fill none) (layer "F.SilkS"))']
    for i, name in enumerate(DEVKIT_J1):
        shape = "rect" if i == 0 else "circle"
        lines.append(f'  (pad "{i + 1}" thru_hole {shape} (at 0 {i * pitch:.2f}) (size 1.7 1.7) (drill 1.0) (layers "*.Cu" "*.Mask") (pinfunction "{name}"))')
    for i, name in enumerate(DEVKIT_J3):
        shape = "rect" if i == 0 else "circle"
        lines.append(f'  (pad "{i + 23}" thru_hole {shape} (at {row} {i * pitch:.2f}) (size 1.7 1.7) (drill 1.0) (layers "*.Cu" "*.Mask") (pinfunction "{name}"))')
    lines.append(')')
    with open(path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")


def write_devkit32_fp(path):
    """ESP32-DevKitC V4 auf 2 x 1x19 Buchsenleisten. Masse vor dem Bestellen am echten Board pruefen."""
    pitch, row, n = 2.54, 25.4, len(DEVKIT32_L)
    end = (n - 1) * pitch
    font = '(effects (font (size 1 1) (thickness 0.2)))'
    lines = ['(footprint "ESP32-DevKitC-V4_Socket"', '  (version 20221018) (generator "gen_netlist.py")',
             '  (layer "F.Cu")',
             f'  (descr "ESP32-DevKitC V4 (WROOM-32E) auf zwei Buchsenleisten 1x{n}, Reihenabstand 25,4 mm. '
             f'Pad 1-{n} = linke Leiste, Pad {n + 1}-{2 * n} = rechte Leiste. Antenne zeigt nach oben (Pin 1).")',
             '  (tags "ESP32 DevKitC Bluetooth")', '  (attr through_hole)',
             f'  (fp_text reference "REF**" (at 12.7 {end - 3:.2f}) (layer "F.SilkS") {font})',
             f'  (fp_text value "ESP32-DevKitC V4" (at 12.7 {end + 5:.2f}) (layer "F.Fab") {font})',
             f'  (fp_text user "ANTENNE" (at 12.7 -4.5) (layer "F.Fab") {font})',
             f'  (fp_text user "USB" (at 12.7 {end + 3.2:.2f}) (layer "F.SilkS") {font})',
             # Umriss Board ca. 54 x 28 mm, das WROOM-Modul ragt oben ueber das Board hinaus
             f'  (fp_rect (start -1.3 -7.0) (end 26.7 {end + 3.3:.2f}) (stroke (width 0.1) (type solid)) (fill none) (layer "F.Fab"))',
             f'  (fp_rect (start -1.8 -1.8) (end 1.8 {end + 1.8:.2f}) (stroke (width 0.05) (type solid)) (fill none) (layer "F.CrtYd"))',
             f'  (fp_rect (start 23.6 -1.8) (end 27.2 {end + 1.8:.2f}) (stroke (width 0.05) (type solid)) (fill none) (layer "F.CrtYd"))',
             f'  (fp_rect (start -1.4 -1.4) (end 1.4 {end + 1.4:.2f}) (stroke (width 0.2) (type solid)) (fill none) (layer "F.SilkS"))',
             f'  (fp_rect (start 24.0 -1.4) (end 26.8 {end + 1.4:.2f}) (stroke (width 0.2) (type solid)) (fill none) (layer "F.SilkS"))']
    for col, names, x in ((0, DEVKIT32_L, 0.0), (1, DEVKIT32_R, row)):
        for i, name in enumerate(names):
            shape = "rect" if i == 0 and col == 0 else "circle"
            pin = name.rstrip("23") if name.startswith("GND") else name
            lines.append(f'  (pad "{col * n + i + 1}" thru_hole {shape} (at {x} {i * pitch:.2f}) (size 1.7 1.7) (drill 1.0) '
                         f'(layers "*.Cu" "*.Mask") (pinfunction "{pin}"))')
    lines.append(')')
    with open(path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")


def write_pad_module_fp(path, name):
    """Modulplatz: Umriss des Moduls im Bestueckungsdruck, Loetpads (2,54-mm-Raster) links und rechts davon.
    Pad 1..n links von oben, danach rechts von oben. Jedes Pad traegt seinen Anschlussnamen."""
    w, h, left, right, title = PAD_MODULES[name]
    pitch, gap = 2.54, 2.3                     # Pad-Mitte -> Modulumriss
    span = (max(len(left), len(right)) - 1) * pitch
    cy = span / 2
    x_r = w + 2 * gap
    font = '(effects (font (size 1 1) (thickness 0.2)))'
    lines = [f'(footprint "{name}"', '  (version 20221018) (generator "gen_netlist.py")', '  (layer "F.Cu")',
             f'  (descr "Modulplatz {title}: Modul im Umriss festkleben, mit kurzen Draehten an die Pads. '
             f'Koerper {w:g} x {h:g} mm (am Modul nachmessen).")',
             '  (tags "Musikbox Modulplatz")', '  (attr through_hole)',
             f'  (fp_text reference "REF**" (at {x_r / 2:.2f} {cy:.2f}) (layer "F.Fab") {font})',
             f'  (fp_text value "{name}" (at {x_r / 2:.2f} {cy + 2:.2f}) (layer "F.Fab") {font})',
             f'  (fp_text user "{title}" (at {x_r / 2:.2f} {cy - h / 2 + 2.0:.2f}) (layer "F.SilkS") {font})',
             f'  (fp_rect (start {gap:.2f} {cy - h / 2:.2f}) (end {x_r - gap:.2f} {cy + h / 2:.2f}) '
             '(stroke (width 0.2) (type solid)) (fill none) (layer "F.SilkS"))',
             f'  (fp_rect (start {gap:.2f} {cy - h / 2:.2f}) (end {x_r - gap:.2f} {cy + h / 2:.2f}) '
             '(stroke (width 0.1) (type solid)) (fill none) (layer "F.Fab"))',
             f'  (fp_rect (start -1.4 {min(cy - h / 2, -1.4) - 0.4:.2f}) (end {x_r + 1.4:.2f} {max(cy + h / 2, span + 1.4) + 0.4:.2f}) '
             '(stroke (width 0.05) (type solid)) (fill none) (layer "F.CrtYd"))']
    num = 1
    for x, names, anchor in ((0.0, left, "left"), (x_r, right, "right")):
        y0 = cy - (len(names) - 1) * pitch / 2
        for i, pin in enumerate(names):
            y = y0 + i * pitch
            shape = "rect" if num == 1 else "circle"
            lines.append(f'  (pad "{num}" thru_hole {shape} (at {x:.2f} {y:.2f}) (size 1.8 1.8) (drill 1.0) '
                         f'(layers "*.Cu" "*.Mask") (pinfunction "{pin}"))')
            tx = gap + 0.7 if anchor == "left" else x_r - gap - 0.7
            just = "left" if anchor == "left" else "right"
            lines.append(f'  (fp_text user "{pin}" (at {tx:.2f} {y:.2f}) (layer "F.SilkS") '
                         f'(effects (font (size 1 1) (thickness 0.2)) (justify {just})))')
            num += 1
    lines.append(')')
    with open(path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")


# Gegenstellen der Steckverbinder fuer die Kabeltabelle
CABLE_FAR = {
    ("J1", "1"): "Zelle Plus (Loetfahne)", ("J1", "2"): "Zelle Minus (Loetfahne)",
    ("J2", "1"): "Schalter", ("J2", "2"): "Schalter",
    ("J3", "1"): "PN5180 5V", ("J3", "2"): "PN5180 GND", ("J3", "3"): "PN5180 3.3V (Elechouse-Modul: offen lassen, JP1 ziehen)",
    ("J3", "4"): "-", ("J3", "5"): "PN5180 SCK", ("J3", "6"): "PN5180 MOSI", ("J3", "7"): "PN5180 MISO",
    ("J3", "8"): "PN5180 NSS", ("J3", "9"): "PN5180 BUSY", ("J3", "10"): "PN5180 RST",
    ("J4", "1"): "SD-Breakout 3V", ("J4", "2"): "SD-Breakout GND", ("J4", "3"): "SD-Breakout CLK",
    ("J4", "4"): "SD-Breakout CMD (SPI: SI)", ("J4", "5"): "SD-Breakout DAT0 (SPI: SO)",
    ("J5", "1"): "LED-Ring 5V/VCC", ("J5", "2"): "LED-Ring DIN (Eingang, nicht DOUT)", ("J5", "3"): "LED-Ring GND",
    ("J6", "1"): "Taster Play (andere Seite an J6.4)", ("J6", "2"): "Taster Vor", ("J6", "3"): "Taster Zurueck", ("J6", "4"): "gemeinsame Masse der Taster",
    ("J7", "1"): "EC11 A", ("J7", "2"): "EC11 C (Mitte)", ("J7", "3"): "EC11 B",
    ("J8", "1"): "Buchse Spitze (L)", ("J8", "2"): "Buchse Ring (R)", ("J8", "3"): "Buchse Schaft (GND) und eine Seite des Schaltkontakts",
    ("J8", "4"): "Buchse Schaltkontakt, andere Seite (ohne Stecker geschlossen)",
    ("J9", "1"): "USB-C-Breakout VBUS (5 V)", ("J9", "2"): "USB-C-Breakout GND",
    ("J10", "1"): "ESP-Prog EN", ("J10", "2"): "ESP-Prog VDD (nur Pegel; die Box nicht darueber speisen)", ("J10", "3"): "ESP-Prog TXD0",
    ("J10", "4"): "ESP-Prog GND", ("J10", "5"): "ESP-Prog RXD0", ("J10", "6"): "ESP-Prog IO0 (Boot)",
    ("J11", "1"): "ESP-Prog EN", ("J11", "2"): "ESP-Prog VDD (3,3 V von U6)", ("J11", "3"): "ESP-Prog TXD0",
    ("J11", "4"): "ESP-Prog GND", ("J11", "5"): "ESP-Prog RXD0", ("J11", "6"): "ESP-Prog IO0 (Boot)",
    ("J12", "1"): "Logikanalysator I2S BCLK", ("J12", "2"): "Logikanalysator I2S LRCK", ("J12", "3"): "Logikanalysator I2S DOUT",
    ("J12", "4"): "Logikanalysator UART S3 -> U6", ("J12", "5"): "Logikanalysator UART U6 -> S3", ("J12", "6"): "Logikanalysator Kopfhoerer-Erkennung",
    ("J12", "7"): "Logikanalysator Verstaerker-Enable", ("J12", "8"): "Logikanalysator GND",
}


def write_csvs(used):
    with open(os.path.join(HW, "stueckliste.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f, delimiter=";")
        w.writerow(["Ref", "Wert", "Footprint", "Funktion", "Bezug/Hinweis"])
        for ref, val, fp, descr, note in PARTS:
            w.writerow([ref, val, fp, descr, note])
    with open(os.path.join(HW, "verdrahtung.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f, delimiter=";")
        w.writerow(["Stecker", "Pin", "Signal", "Gegenstelle"])
        for ref, val, *_ in PARTS:
            if not ref.startswith("J") or ref.startswith("JP"):
                continue
            for p in range(1, PAD_COUNT[ref] + 1):
                w.writerow([f"{ref} {val}", p, used.get((ref, str(p)), "-"), CABLE_FAR.get((ref, str(p)), "")])
    # Pinbelegung des DevKits
    with open(os.path.join(HW, "pinbelegung-devkit.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f, delimiter=";")
        w.writerow(["Leiste", "Pin", "Name", "Netz"])
        for i, n in enumerate(DEVKIT_J1):
            w.writerow(["J1", i + 1, n, used.get(("U1", str(i + 1)), "offen")])
        for i, n in enumerate(DEVKIT_J3):
            w.writerow(["J3", i + 1, n, used.get(("U1", str(i + 23)), "offen")])
        for i, n in enumerate(DEVKIT32_PINS):
            leiste = "U6 links" if i < len(DEVKIT32_L) else "U6 rechts"
            pin = i + 1 if i < len(DEVKIT32_L) else i + 1 - len(DEVKIT32_L)
            name = n.rstrip("23") if n.startswith("GND") else n
            w.writerow([leiste, pin, name, used.get(("U6", str(i + 1)), "offen")])


if __name__ == "__main__":
    used = check()
    os.makedirs(os.path.join(KICAD, "Musikbox.pretty"), exist_ok=True)
    write_netlist(os.path.join(KICAD, "musikbox-traeger.net"))
    write_devkit_fp(os.path.join(KICAD, "Musikbox.pretty", "ESP32-S3-DevKitC-1_Socket.kicad_mod"))
    write_devkit32_fp(os.path.join(KICAD, "Musikbox.pretty", "ESP32-DevKitC-V4_Socket.kicad_mod"))
    for name in PAD_MODULES:
        write_pad_module_fp(os.path.join(KICAD, "Musikbox.pretty", name + ".kicad_mod"), name)
    with open(os.path.join(KICAD, "fp-lib-table"), "w") as f:
        f.write('(fp_lib_table\n  (version 7)\n  (lib (name "Musikbox")(type "KiCad")(uri "${KIPRJMOD}/Musikbox.pretty")(options "")(descr "Musikbox-Footprints"))\n)\n')
    write_csvs(used)
    print(f"{len(PARTS)} Bauteile, {len(NETS)} Netze, {len(used)} verbundene Pads - Pruefung ok")

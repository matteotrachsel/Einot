#!/usr/bin/env python3
"""BOM und Bestueckungsliste (CPL) im Format von JLCPCB, direkt aus der Platine (mit KiCads Python).

Schreibt nach hardware/kicad/fertigung/:
  musikbox-traeger-bom-jlc.csv   Comment, Designator, Footprint, LCSC Part #
  musikbox-traeger-cpl-jlc.csv   Designator, Mid X, Mid Y, Layer, Rotation

Koordinaten wie in den Gerbers (absolut, Y nach oben), damit JLCDFM Bauteile und Pads deckungsgleich sieht.
Befestigungsloecher (H*) sind keine Bauteile und fehlen. LCSC-Nummern stehen in LCSC unten; leere Felder
(U1, U6) fuellt JLCPCB beim Bestellen per Suche, oder die Teile werden von Hand bestueckt.

Aufruf:  python gen_jlc_assembly.py [platine.kicad_pcb]
"""
import csv
import os
import sys
from collections import OrderedDict

import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
KICAD = os.path.join(HERE, "..", "kicad")
PCB = os.path.join(KICAD, "musikbox-traeger.kicad_pcb")
OUT = os.path.join(KICAD, "fertigung")

# Lesbare Bezeichnung fuer Teile, deren Wert ein Modulname ist (auf der Platine sitzt nur die Buchsenleiste)
# (Englisch, damit die Teilesuche von JLCPCB etwas findet)
SOCKET_COMMENT = {
    "U1": "Female header 1x22 2.54mm x2 (socket for ESP32-S3-DevKitC-1)",
    "U6": "Female header 1x19 2.54mm x2 (socket for ESP32-DevKitC V4)",
    "U2": "Female header 1x4 2.54mm (socket for Pololu S7V8F3)",
    "U3": "Female header 1x4 2.54mm (socket for Pololu U1V11F5)",
    "U4": "Female header 1x7 2.54mm (socket for MAX98357A breakout)",
}


# Modulplaetze: nur Loetpads, das Modul wird von Hand aufgeklebt und verdrahtet -> nichts zu bestuecken
HAND_MODULES = {"U7", "U8", "U9"}


def part_comment(ref, value, footprint):
    """Bauteilbeschreibung statt Netzname (Stecker heissen im Schaltplan nach ihrer Funktion)."""
    if footprint.startswith("JST_XH_"):
        n = footprint.split("_1x")[1][:2].lstrip("0")
        return f"JST XH {n}P vertical B{n}B-XH-A"
    if footprint.startswith("PinHeader_1x"):
        n = footprint.split("_1x")[1][:2].lstrip("0")
        return f"Male header 1x{n} 2.54mm vertical"
    if footprint.startswith("PinHeader_2x03"):
        return "Male header 2x3 2.54mm vertical"
    if footprint.startswith("IDC-Header_2x05"):
        return "Box header 2x5 2.54mm vertical"
    if footprint.startswith("DIP-14"):
        return "SN74AHCT125N"
    if ref.startswith("R"):
        return f"{value} 1% 0.25W metal film"
    if ref.startswith("C"):
        v = value.replace("u", "uF").replace("n", "nF")
        return f"{v} electrolytic" if footprint.startswith("CP_") else f"{v} ceramic X7R"
    return value

# LCSC-Teilenummern (= JLCPCB-Teilenummern) nach Kommentar. Nur auf der LCSC/JLCPCB-Produktseite geprueft
# eingetragene Nummern; Stand 2026-11-30, Lagerbestand vor dem Bestellen pruefen.
# U1/U6 bewusst ohne Nummer: ein Footprint mit ZWEI Buchsenleisten, JLCPCB bestueckt nur ein Teil pro
# Bezeichner (1x22 waere C7499337, 1x19 C319202) -> von Hand einloeten oder Footprint teilen.
LCSC = {
    "470uF 10V electrolytic": "C713361",             # Panasonic EEUFC1A471, D8 x 11,5, RM 3,5
    "100uF 10V electrolytic": "C1593987",            # Rubycon 10MH7100MEFC6.3X7, D6,3, RM 2,5
    "10uF ceramic X7R": "C531341",                   # TDK FG26X7R1E106KRT06, 25 V, RM 5,0
    "100nF ceramic X7R": "C5632426",                 # KNSCHA 178MU0002, 50 V, RM 5,08
    "10nF ceramic X7R": "C5632432",                  # KNSCHA 178MU0008, 50 V, RM 5,08
    "470k 1% 0.25W metal film": "C58640",            # UNI-ROYAL MFR0W4F4703A50
    "4k7 1% 0.25W metal film": "C57204",             # UNI-ROYAL MFR0W4F4701A50
    "330 1% 0.25W metal film": "C58608",             # UNI-ROYAL MFR0W4F3300A50
    "33 1% 0.25W metal film": "C58650",              # UNI-ROYAL MFR0W4F330JA50
    "10k 1% 0.25W metal film": "C57436",             # UNI-ROYAL MFR0W4F1002A50
    "220 1% 0.25W metal film": "C57439",             # UNI-ROYAL MFR0W4F2200A50
    "1k 1% 0.25W metal film": "C57435",              # UNI-ROYAL MFR0W4F1001A50
    "2k2 1% 0.25W metal film": "C58595",             # UNI-ROYAL MFR0W4F2201A50
    "0 1% 0.25W metal film": "C95441",               # UNI-ROYAL MFR0W4F0000A50 (0 Ohm)
    "JST XH 2P vertical B2B-XH-A": "C158012",        # JST B2B-XH-A(LF)(SN)
    "JST XH 3P vertical B3B-XH-A": "C144394",        # JST B3B-XH-A(LF)(SN)
    "JST XH 4P vertical B4B-XH-A": "C144395",        # JST B4B-XH-A(LF)(SN)
    "JST XH 5P vertical B5B-XH-A": "C157991",        # JST B5B-XH-A(LF)(SN)
    "JST XH 6P vertical B6B-XH-A": "C144397",        # JST B6B-XH-A(LF)(SN)
    "Box header 2x5 2.54mm vertical": "C5665",       # BOOMELE 2.54-2*5P Wannenstecker
    "Male header 1x2 2.54mm vertical": "C492401",    # XFCN PZ254V-11-02P
    "Male header 1x1 2.54mm vertical": "C81276",     # BOOMELE 2.54-1*1P
    "Female header 1x4 2.54mm (socket for Pololu S7V8F3)": "C2718488",    # BOOMELE 2.54-1*4P
    "Female header 1x4 2.54mm (socket for Pololu U1V11F5)": "C2718488",
    "Female header 1x7 2.54mm (socket for MAX98357A breakout)": "C2832270",  # XFCN PM254V-11-07-H85
    "SN74AHCT125N": "C354152",                       # TI SN74AHCT125N, DIP-14
}


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else PCB
    board = pcbnew.LoadBoard(path)
    groups = OrderedDict()
    cpl = []
    for fp in sorted(board.GetFootprints(), key=lambda f: (f.GetReference()[0], int("".join(c for c in f.GetReference() if c.isdigit()) or 0))):
        ref = fp.GetReference()
        if ref.startswith("H") or ref in HAND_MODULES:
            continue
        footprint = str(fp.GetFPID().GetLibItemName())
        comment = SOCKET_COMMENT.get(ref) or part_comment(ref, fp.GetValue(), footprint)
        groups.setdefault((comment, footprint), []).append(ref)
        # JLCPCB erwartet die Bauteilmitte; der Ursprung der THT-Footprints liegt aber auf Pin 1.
        # Mitte = Mitte des Pad-Rechtecks (bei allen Teilen hier symmetrisch zum Koerper).
        xs = [pcbnew.ToMM(p.GetPosition().x) for p in fp.Pads()]
        ys = [pcbnew.ToMM(p.GetPosition().y) for p in fp.Pads()]
        cx, cy = (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2
        cpl.append([ref, f"{cx:.4f}mm", f"{-cy:.4f}mm",
                    "Bottom" if fp.IsFlipped() else "Top", f"{fp.GetOrientationDegrees() % 360:g}"])

    os.makedirs(OUT, exist_ok=True)
    bom_path = os.path.join(OUT, "musikbox-traeger-bom-jlc.csv")
    with open(bom_path, "w", newline="", encoding="utf-8") as fh:
        w = csv.writer(fh)
        w.writerow(["Comment", "Designator", "Footprint", "LCSC Part #"])
        for (comment, footprint), refs in groups.items():
            w.writerow([comment, ",".join(refs), footprint, LCSC.get(comment, "")])
    cpl_path = os.path.join(OUT, "musikbox-traeger-cpl-jlc.csv")
    with open(cpl_path, "w", newline="", encoding="utf-8") as fh:
        w = csv.writer(fh)
        w.writerow(["Designator", "Mid X", "Mid Y", "Layer", "Rotation"])
        w.writerows(cpl)
    print(f"JLC-BOM: {len(groups)} Positionen, CPL: {len(cpl)} Bauteile -> {OUT}")


if __name__ == "__main__":
    main()

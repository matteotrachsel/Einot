#!/usr/bin/env python3
"""Komplette Einkaufsliste (BOM) fuer eine fertige Musikbox.

Liest die Bauteile der Traegerplatine aus hardware/stueckliste.csv (von gen_netlist.py erzeugt)
und ergaenzt alles, was nicht auf der Platine sitzt: Module am Kabel, Strom, Gehaeuse, Kleinteile.

Schreibt hardware/stueckliste-box.csv und hardware/stueckliste-box.md.
Preise sind grobe Schaetzungen in CHF (Stand 2026, Schweizer Haendler bzw. AliExpress) und dienen
nur zur Budgetplanung.

Aufruf:  python hardware/tools/gen_bom.py
"""
import csv
import os
from collections import OrderedDict

HW = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

# Module auf der Platine: Ref -> (Preis CHF, Bezugsbeispiel)
MODULES = {
    "U1": (18.0, "Waveshare ESP32-S3-DEV-KIT-N16R8, Bastelgarage.ch, AliExpress"),
    "U2": (12.0, "Pololu #2122 (S7V8F3), Pololu / Eckstein"),
    "U3": (6.0, "Pololu #2562 (U1V11F5), Pololu / Eckstein"),
    "U4": (7.0, "Adafruit #3006, Distrelec / Bastelgarage.ch"),
    "U5": (1.0, "SN74AHCT125N, Distrelec / Mouser"),
    "U6": (12.0, "Espressif ESP32-DevKitC-32E (WROOM-32E), Mouser / AliExpress"),
    "U7": (2.5, "TP5000-Modul 1 A, AliExpress (vor dem Einbau ohne Zelle auf 3,6 V pruefen)"),
    "U8": (1.5, "Schutzplatine 1S LiFePO4 >= 3 A, AliExpress"),
    "U9": (4.0, "GY-PCM5102 (violett), AliExpress; Loetbruecken FLT L, DEMP L, XSMT H, FMT L"),
}

# Alles ausser den Platinenbauteilen: (Gruppe, Menge, Bauteil, Spezifikation, Bezugsbeispiel, CHF/Stk, Hinweis)
EXTRA = [
    # Traegerplatine: Leiterplatte und Steck-/Montageteile
    ("Trägerplatine", 1, "Leiterplatte", "2 Lagen, 144,5 x 99,5 mm, 1,6 mm, HASL", "JLCPCB (5 Stk. Mindestmenge)", 35.0,
     "Gerber-ZIP: hardware/kicad/fertigung/; Preis fuer 5 Stk. inkl. Versand"),
    ("Trägerplatine", 4, "Buchsenleiste 1x22", "2,54 mm, gerade", "AliExpress / Distrelec", 0.6, "U1 (2) + Reserve"),
    ("Trägerplatine", 2, "Buchsenleiste 1x19", "2,54 mm, gerade", "AliExpress / Distrelec", 0.6, "U6; oder 1x22 kuerzen"),
    ("Trägerplatine", 2, "Buchsenleiste 1x4", "2,54 mm", "AliExpress / Distrelec", 0.2, "U2, U3"),
    ("Trägerplatine", 1, "Buchsenleiste 1x7", "2,54 mm", "AliExpress / Distrelec", 0.3, "U4"),
    ("Trägerplatine", 1, "IC-Sockel DIP-14", "Praezision oder Federkontakt", "Distrelec", 0.4, "U5"),
    ("Trägerplatine", 1, "Stiftleiste 1x40", "2,54 mm, abbrechbar", "AliExpress / Distrelec", 0.5,
     "J2, JP1, JP2, TP1-TP4"),
    ("Trägerplatine", 2, "Jumper", "2,54 mm", "AliExpress", 0.1, "JP1 gesteckt, JP2 Reserve"),
    ("Trägerplatine", 1, "Schaumklebeband doppelseitig", "ca. 1 mm, 20 cm", "Baumarkt", 2.0,
     "Module U7, U8, U9 auf ihre Plaetze kleben"),
    ("Trägerplatine", 1, "Schaltdraht 0,25 mm²", "verzinnt, 1 m", "Sortiment", 1.0, "Module an ihre Loetpads (17 kurze Draehte)"),
    ("Trägerplatine", 4, "Abstandsbolzen M3 x 10", "Messing, Innen/Innen", "AliExpress-Sortiment", 0.2, ""),
    ("Trägerplatine", 4, "Schraube M3 x 6", "Zylinderkopf", "Sortiment", 0.05, "Platine auf Bolzen"),
    ("Trägerplatine", 4, "Senkschraube M3 x 12", "Senkkopf", "Sortiment", 0.05, "Bolzen von unten durch den Boden"),

    # Peripherie am Kabel
    ("Peripherie", 1, "RFID-Leser PN5180", "NFC-Modul 13,56 MHz, ISO 15693, mit Antenne", "AliExpress", 12.0,
     "Masse nachmessen (Modell: 85 x 60 mm)"),
    ("Peripherie", 1, "Flachbandkabel 10-pol. mit 2 IDC-Buchsen 2x5", "2,54 mm, ca. 20 cm", "AliExpress / Distrelec",
     2.5, "J3 zum PN5180; Pinbelegung siehe verdrahtung.csv"),
    ("Peripherie", 1, "LED-Ring 24 x WS2812B", "Aussen 65,6 mm, innen 52,3 mm", "Adafruit #1586 oder Nachbau", 10.0,
     "Nachbau: Lochkreis Ø59 nachmessen"),
    ("Peripherie", 1, "Lautsprecher 50 mm", "Breitband, 4 Ohm, 3 W, Korb Ø <= 51 mm, Tiefe <= 30 mm", "AliExpress, Visaton",
     6.0, "muss in den LED-Ring passen; 8 Ohm geht, ist leiser"),
    ("Peripherie", 3, "Arcade-Taster 24 mm", "Schraubmutter, Mikroschalter, verschiedene Farben", "AliExpress", 1.5,
     "Gewinde muss fuer 9 mm Holz reichen"),
    ("Peripherie", 1, "Drehgeber EC11", "20 Rastungen, 6-mm-Achse (D oder geriffelt)", "AliExpress / Distrelec", 1.5,
     "Taster im Drehgeber bleibt unbenutzt"),
    ("Peripherie", 1, "Drehknopf Ø30", "fuer 6-mm-Achse, Holz oder Kunststoff", "AliExpress / Etsy", 3.0, ""),
    ("Peripherie", 1, "Klinkenbuchse 3,5 mm stereo", "Einbau, Gewinde M6 (Loch Ø6,2), mit Schaltkontakt", "Distrelec / AliExpress",
     2.0, "J8, Vorderwand; Kontakt muss beim Einstecken oeffnen (siehe README)"),
    ("Peripherie", 1, "microSD-Breakout", "3,3 V, ohne Pegelwandler", "Adafruit #4682", 4.0, "J4"),
    ("Peripherie", 1, "microSD-Karte", "16-32 GB, FAT32", "beliebig", 8.0, ""),
    ("Peripherie", 1, "JST-XH-Kabelsatz", "2- bis 6-pol., vorgecrimpt, je 20 cm", "AliExpress-Sortiment", 5.0,
     "J1, J4-J9"),
    ("Peripherie", 1, "Litze 0,25 mm²", "verschiedene Farben, je 1 m", "Sortiment", 3.0, "Taster, Lautsprecher, Schalter"),

    # Strom
    ("Strom", 1, "Akku LiFePO4 26650", "3,2 V, 3000-4000 mAh", "Akkuteile.ch / Nkon", 10.0, "nur LiFePO4, kein Li-Ion"),
    ("Strom", 1, "Akkuhalter 1 x 26650", "mit Litzen", "AliExpress", 2.0, "Litzen mit JST-XH-Stecker an J1"),
    ("Strom", 1, "USB-C-Buchse (Breakout)", "nur Strom, MIT 5,1-kOhm-CC-Widerstaenden", "AliExpress", 1.5,
     "ohne CC-Widerstaende liefern USB-C-Netzteile keinen Strom"),
    ("Strom", 1, "Kippschalter Ein/Aus", "1-polig, >= 2 A, Gewinde M6", "Distrelec / AliExpress", 2.0, "an J2"),

    # Gehaeuse
    ("Gehäuse", 1, "Birke-Multiplex 9 mm", "Zuschnitt nach hardware/gehaeuse/zuschnitt.csv (ca. 660 x 310 mm)",
     "Baumarkt (Jumbo, Hornbach) oder Schreinerei", 20.0, "6 Platten"),
    ("Gehäuse", 1, "Vierkantleiste 12 x 12 mm", "Buche oder Kiefer, 0,5 m", "Baumarkt", 3.0, "4 Eckleisten zu 122 mm"),
    ("Gehäuse", 4, "Spanplattenschraube 3,5 x 25", "Senkkopf", "Sortiment", 0.05, "Boden in die Eckleisten"),
    ("Gehäuse", 4, "Gummifuss Ø15", "selbstklebend", "Baumarkt", 0.3, ""),
    ("Gehäuse", 4, "Abstandshalter 10 mm + Holzschraube 2,5 x 12", "fuer PN5180", "Sortiment", 0.2,
     "PN5180 unter die Figurenmulde"),
    ("Gehäuse", 1, "Holzleim", "wasserfest (D3)", "Baumarkt", 6.0, ""),
    ("Gehäuse", 1, "Hartwachsoel", "speichelfest nach EN 71-3", "Baumarkt (z. B. Osmo 3032)", 15.0, "Kleinmenge reicht"),
    ("Gehäuse", 1, "Schleifpapier", "Koernung 120, 180, 240", "Baumarkt", 4.0, ""),
    ("Gehäuse", 1, "Heisskleber oder Montagekleber", "", "Baumarkt", 3.0, "Lautsprecher, LED-Ring, USB-C, microSD"),
    ("Gehäuse", 1, "Opal-Acryl 3 mm (optional)", "Ring Ø66/Ø52 oder Streifen", "Laserzuschnitt / Bastelbedarf", 4.0,
     "streut das LED-Licht hinter den Lichtloechern"),

    # Figuren
    ("Figuren", 10, "NFC-Tag ICODE SLIX/SLIX2", "ISO 15693, Sticker oder Scheibe Ø25 mm", "AliExpress / Zipnfc", 1.0,
     "kein NTAG/MIFARE: der PN5180 liest hier ISO 15693"),
    ("Figuren", 10, "Spielfigur", "Holz oder Kunststoff, Standfuss <= Ø65 mm", "nach Wahl", 0.0,
     "Tag unter den Fuss kleben; vorhandene Tonies funktionieren auch"),
]


def pcb_parts():
    """Passive Bauteile und Stecker der Platine, nach Wert zusammengefasst."""
    with open(os.path.join(HW, "stueckliste.csv"), encoding="utf-8") as fh:
        rows = list(csv.DictReader(fh, delimiter=";"))
    groups = OrderedDict()
    modules = []
    for r in rows:
        ref, val, fp = r["Ref"], r["Wert"], r["Footprint"]
        if ref.startswith("U"):
            modules.append(r)
            continue
        if ref.startswith(("H", "TP", "JP", "J2")):
            continue   # Bohrungen, Messpunkte und Jumper sind oben als Stiftleiste/Montageteile erfasst
        if ref.startswith("R"):
            key = ("Widerstand " + val, "Metallschicht 0,25 W, 1 %, axial RM 7,62", 0.1)
        elif ref.startswith("C"):
            elko = fp.startswith("Capacitor_THT:CP")
            spec = ("Elko radial, Low-ESR" if elko else "Keramik, RM 5 mm") + (", " + r["Bezug/Hinweis"] if r["Bezug/Hinweis"] and not elko else "")
            key = ("Kondensator " + val, spec, 0.4 if elko else 0.15)
        elif fp.startswith("Connector_JST"):
            pins = fp.split("_1x")[1][:2].lstrip("0")
            key = (f"JST-XH-Stiftleiste {pins}-pol.", "stehend, B" + pins + "B-XH-A", 0.15)
        elif fp.startswith("Connector_IDC"):
            key = ("Wannenstecker 2x5", "2,54 mm, stehend", 0.3)
        else:
            key = (val, fp, 0.2)
        groups.setdefault(key, []).append(ref)
    out = []
    for m in modules:
        price, src = MODULES.get(m["Ref"], (0.0, m["Bezug/Hinweis"]))
        out.append(("Module", 1, f"{m['Wert']} ({m['Ref']})", m["Funktion"], src, price, ""))
    for (name, spec, price), refs in groups.items():
        out.append(("Trägerplatine", len(refs), name, spec, "Distrelec / Reichelt / Sortiment", price, ", ".join(refs)))
    return out


def main():
    rows = pcb_parts() + EXTRA
    order = ["Module", "Trägerplatine", "Peripherie", "Strom", "Gehäuse", "Figuren"]
    rows.sort(key=lambda r: order.index(r[0]))
    header = ["Pos", "Gruppe", "Menge", "Bauteil", "Spezifikation", "Bezug (Beispiel)", "ca. CHF/Stk", "ca. CHF", "Hinweis / Ref"]
    table, total, sums = [], 0.0, OrderedDict()
    for i, (grp, qty, name, spec, src, price, note) in enumerate(rows, 1):
        line = qty * price
        total += line
        sums[grp] = sums.get(grp, 0.0) + line
        table.append([i, grp, qty, name, spec, src, f"{price:.2f}", f"{line:.2f}", note])

    with open(os.path.join(HW, "stueckliste-box.csv"), "w", newline="", encoding="utf-8") as fh:
        w = csv.writer(fh, delimiter=";")
        w.writerow(header)
        w.writerows(table)
        w.writerow(["", "", "", "Summe", "", "", "", f"{total:.2f}", "grobe Schaetzung"])

    md = ["# Musikbox – komplette Stückliste", "",
          "Erzeugt von `hardware/tools/gen_bom.py` aus `stueckliste.csv` (Trägerplatine) und den Listen im Skript.",
          "Nicht von Hand ändern. Preise sind grobe Schätzungen in CHF (Stand 2026) zur Budgetplanung.", "",
          "| Gruppe | ca. CHF |", "|---|---:|"]
    md += [f"| {g} | {v:.0f} |" for g, v in sums.items()]
    md += [f"| **Total** | **{total:.0f}** |", ""]
    for grp in order:
        md += [f"## {grp}", "", "| Pos | Menge | Bauteil | Spezifikation | Bezug (Beispiel) | ca. CHF | Hinweis / Ref |",
               "|---:|---:|---|---|---|---:|---|"]
        md += [f"| {r[0]} | {r[2]} | {r[3]} | {r[4]} | {r[5]} | {r[7]} | {r[8]} |" for r in table if r[1] == grp]
        md.append("")
    md += ["## Werkzeug (nicht in der Summe)", "",
           "Lötkolben, Seitenschneider, Abisolierzange, Multimeter, Akkuschrauber oder Ständerbohrmaschine, "
           "Holzbohrer 4/5/6,5/7 mm, Forstnerbohrer 15/16/24/70 mm, Stechbeitel, Zwingen, Feile.", ""]
    with open(os.path.join(HW, "stueckliste-box.md"), "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(md))
    print(f"{len(table)} Positionen, ca. CHF {total:.0f}: " + ", ".join(f"{g} {v:.0f}" for g, v in sums.items()))


if __name__ == "__main__":
    main()

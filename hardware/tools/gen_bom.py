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

# Bezugslinks und Datenblaetter: Schluessel = Ref (Module) oder Anfang des Bauteilnamens, erster Treffer gilt.
# (Bestell-Link, Datenblatt). Konkrete AliExpress-Angebote sind Beispiele (Stand 2026-12-01, Angebote verschwinden
# oft); "ali(...)" ist eine AliExpress-Suche und veraltet nicht. Datenblaetter liegen in hardware/datenblaetter/.
def ali(term):
    return "https://www.aliexpress.com/w/wholesale-" + term.replace(" ", "-") + ".html"


DB = "datenblaetter/"
LINKS = [
    ("U1", "https://www.aliexpress.com/item/1005004965720434.html",
     DB + "esp32-s3-wroom-1_datasheet.pdf, " + DB + "esp32-s3-devkitc-1_v1.1_schematic.pdf"),
    ("U2", "https://www.pololu.com/product/2122", DB + "tps63060_datasheet_s7v8f3.pdf"),
    ("U3", "https://www.pololu.com/product/2562", "https://www.pololu.com/product/2562/specs"),
    ("U4", "https://www.aliexpress.com/item/1005006264217290.html",
     DB + "max98357a_datasheet.pdf, " + DB + "adafruit-max98357-guide.pdf"),
    ("U5", "https://www.aliexpress.com/item/1005005486069256.html", DB + "sn74ahct125_datasheet.pdf"),
    ("U6", ali("esp32 devkitc v4 wroom 32e"),
     DB + "esp32-wroom-32e_datasheet.pdf, " + DB + "esp32-devkitc-v4_schematic.pdf"),
    ("U7", ali("tp5000 lifepo4 charger"), "https://components101.com/sites/default/files/component_datasheet/TP5000-Datasheet.pdf"),
    ("U8", ali("1s bms lifepo4"), ""),
    ("U9", "https://www.aliexpress.com/item/4000049731410.html", DB + "pcm5102a_datasheet.pdf"),
    ("JST-XH-Stiftleiste", ali("jst xh connector"), DB + "jst-xh_datasheet.pdf"),
    ("Wannenstecker 2x5", ali("idc box header 2x5"), ""),
    ("Widerstand", "https://www.aliexpress.com/item/1005006706508149.html", ""),
    ("Kondensator 470u", ali("470uf 10v low esr"), ""),
    ("Kondensator 100u", ali("100uf 10v electrolytic capacitor"), ""),
    ("Kondensator", "https://www.aliexpress.com/i/2251832188935068.html", ""),
    ("Leiterplatte", "https://jlcpcb.com", ""),
    ("Stiftleiste 2x40", ali("2.54mm double row male pin header 2x40"), ""),
    ("Waermeleitpad", ali("thermal pad double sided adhesive"), ""),
    ("Sicherungshalter", ali("inline mini blade fuse holder"), ""),
    ("Buchsenleiste", "https://www.aliexpress.com/item/33036413973.html", ""),
    ("IC-Sockel DIP-14", ali("dip 14 ic socket"), ""),
    ("Stiftleiste 1x40", ali("2.54mm male pin header 40"), ""),
    ("Jumper", ali("2.54mm jumper cap"), ""),
    ("Schaumklebeband", ali("double sided foam tape 1mm"), ""),
    ("Schaltdraht", ali("24awg solid tinned wire"), ""),
    ("Abstandsbolzen M3", "https://www.aliexpress.com/i/4000033816348.html", ""),
    ("Schraube M3", ali("m3 screw assortment"), ""),
    ("Senkschraube M3", ali("m3 countersunk screw"), ""),
    ("RFID-Leser PN5180", "https://de.aliexpress.com/item/4000268803623.html",
     "https://www.nxp.com/docs/en/data-sheet/PN5180A0XX_C3_C4.pdf"),
    ("Flachbandkabel", ali("idc 10 pin ribbon cable 2x5"), ""),
    ("LED-Ring", "https://nl.aliexpress.com/item/32808302785.html", DB + "ws2812b_datasheet.pdf"),
    ("Lautsprecher", "https://nl.aliexpress.com/item/1005005556642188.html", ""),
    ("Arcade-Taster", "https://www.aliexpress.com/item/32807932269.html", ""),
    ("Drehgeber EC11", ali("ec11 rotary encoder"), "https://tech.alpsalpine.com/e/products/detail/EC11E15244G1/"),
    ("Drehknopf", ali("6mm shaft knob 30mm"), ""),
    ("Klinkenbuchse", ali("3.5mm panel mount jack with switch"), ""),
    ("microSD-Breakout", "https://www.adafruit.com/product/4682", DB + "adafruit-microsd-spi-sdio-guide.pdf"),
    ("microSD-Karte", ali("micro sd card 32gb"), ""),
    ("JST-XH-Kabelsatz", "https://www.aliexpress.com/i/3256806828232544.html", DB + "jst-xh_datasheet.pdf"),
    ("Litze", ali("24awg silicone wire"), ""),
    ("Akku LiFePO4", ali("lifepo4 26650 battery"), ""),
    ("Akkuhalter", ali("26650 battery holder"), ""),
    ("USB-C-Buchse", ali("usb c breakout board"), ""),
    ("Kippschalter", "https://www.aliexpress.com/i/4000484206722.html", ""),
    ("Gummifuss", ali("self adhesive rubber feet 15mm"), ""),
    ("Abstandshalter 10 mm", ali("m3 nylon standoff 10mm"), ""),
    ("NFC-Tag", ali("icode slix2 nfc tag"), ""),
]

# Hinweise zum Bestellen, die die Links ergaenzen
ORDER_NOTES = {
    "U6": "38-Pin-DevKitC mit WROOM-32E nehmen, nicht das 30-Pin-DOIT-Board",
    "U8": "Abschaltung ~3,65 V / ~2,5 V pruefen (Beschreibung oder Datenblatt des Verkaeufers)",
    "Widerstand": "30-Werte-Sortiment; 33 Ohm und 0 Ohm fehlen oft (0 Ohm: Drahtbruecke geht auch)",
    "Buchsenleiste": "1x40 abschneiden (beim Schneiden geht ein Pin verloren)",
    "Klinkenbuchse": "Schaltkontakt noetig (5 Loetfahnen); PJ-392 hat keinen",
    "microSD-Breakout": "AliExpress-Module haben meist Pegelwandler (nur SPI): Adafruit #4682 oder 3,3-V-Modul ohne Wandler",
    "Akku LiFePO4": "Markenzelle bei Akkuteile.ch/Nkon ist verlaesslicher",
    "Akkuhalter": "vorgecrimpte JST-Kabel haben oft vertauschte Farben: Polaritaet vor dem Stecken messen",
}


def links_for(ref, name):
    for key, url, db in LINKS:
        if key == ref or name.startswith(key):
            note = ORDER_NOTES.get(key, "")
            return url, db, note
    return "", "", ""


# Alles ausser den Platinenbauteilen: (Gruppe, Menge, Bauteil, Spezifikation, Bezugsbeispiel, CHF/Stk, Hinweis)
EXTRA = [
    # Traegerplatine: Leiterplatte und Steck-/Montageteile
    ("Trägerplatine", 1, "Leiterplatte", "2 Lagen, 139,5 x 99,5 mm, 1,6 mm, HASL", "JLCPCB (5 Stk. Mindestmenge)", 35.0,
     "Gerber-ZIP: hardware/kicad/fertigung/; Preis fuer 5 Stk. inkl. Versand"),
    ("Trägerplatine", 4, "Buchsenleiste 1x22", "2,54 mm, gerade", "AliExpress / Distrelec", 0.6, "U1 (2) + Reserve"),
    ("Trägerplatine", 2, "Buchsenleiste 1x19", "2,54 mm, gerade", "AliExpress / Distrelec", 0.6, "U6; oder 1x22 kuerzen"),
    ("Trägerplatine", 2, "Buchsenleiste 1x4", "2,54 mm", "AliExpress / Distrelec", 0.2, "U2, U3"),
    ("Trägerplatine", 1, "Buchsenleiste 1x7", "2,54 mm", "AliExpress / Distrelec", 0.3, "U4"),
    ("Trägerplatine", 1, "IC-Sockel DIP-14", "Praezision oder Federkontakt", "Distrelec", 0.4, "U5"),
    ("Trägerplatine", 1, "Stiftleiste 1x40", "2,54 mm, abbrechbar", "AliExpress / Distrelec", 0.5,
     "J2, JP1-JP3, TP1-TP4, J12 (1x8)"),
    ("Trägerplatine", 1, "Stiftleiste 2x40", "2,54 mm, zweireihig, abbrechbar", "AliExpress / Distrelec", 0.6,
     "J10, J11 (je 2x3, ESP-Prog-Belegung)"),
    ("Trägerplatine", 3, "Jumper", "2,54 mm", "AliExpress", 0.1, "JP1 und JP3 gesteckt, JP2 Reserve"),
    ("Trägerplatine", 1, "Schaumklebeband doppelseitig", "ca. 1 mm, 20 cm", "Baumarkt", 2.0,
     "U8 und U9 aufkleben; U7 (Lader wird warm) auf Waermeleitpad oder Nylon-Abstandshalter"),
    ("Trägerplatine", 1, "Waermeleitpad doppelseitig klebend", "ca. 20 x 20 mm, 1 mm", "AliExpress", 1.5,
     "Lader U7 auf die Platine (Schaumband isoliert die Waerme)"),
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
    ("Peripherie", 1, "Drehknopf Ø30", "fuer 6-mm-Achse, MIT Madenschraube", "AliExpress / Etsy", 3.0,
     "nicht nur aufgesteckt: Kleinteil, darf sich nicht abziehen lassen (EN 71-1)"),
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
    ("Strom", 1, "Sicherungshalter fliegend + Flachsicherung 3 A", "Mini-Flachsicherung (ATM) oder 5x20-Halter", "AliExpress / Distrelec", 1.5,
     "direkt am Plus des Akkuhalters: schuetzt Litzen und J1 (die Zelle liefert im Kurzschluss 30-50 A)"),
    ("Strom", 1, "USB-C-Buchse (Breakout)", "nur Strom, MIT 5,1-kOhm-CC-Widerstaenden", "AliExpress", 1.5,
     "ohne CC-Widerstaende liefern USB-C-Netzteile keinen Strom"),
    ("Strom", 1, "Kippschalter Ein/Aus", "1-polig, >= 2 A, Gewinde M6", "Distrelec / AliExpress", 2.0, "an J2"),

    # Gehaeuse
    ("Gehäuse", 1, "Birke-Multiplex 9 mm", "Zuschnitt nach hardware/gehaeuse/zuschnitt.csv (ca. 660 x 310 mm)",
     "Baumarkt (Jumbo, Hornbach) oder Schreinerei", 20.0, "6 Platten"),
    ("Gehäuse", 1, "Vierkantleiste 12 x 12 mm", "Buche (nicht Kiefer: Schrauben im Hirnholz), 0,5 m", "Baumarkt", 3.0, "4 Eckleisten zu 122 mm"),
    ("Gehäuse", 4, "Spanplattenschraube 3,5 x 25", "Senkkopf", "Sortiment", 0.05, "Boden in die Eckleisten"),
    ("Gehäuse", 4, "Gummifuss Ø15", "selbstklebend", "Baumarkt", 0.3, ""),
    ("Gehäuse", 4, "Abstandshalter 10 mm + Holzschraube 2,5 x 18", "fuer PN5180", "Sortiment", 0.2,
     "PN5180 unter die Figurenmulde"),
    ("Gehäuse", 1, "Holzleim", "wasserfest (D3)", "Baumarkt", 6.0, ""),
    ("Gehäuse", 1, "Hartwachsoel", "speichelfest nach EN 71-3", "Baumarkt (z. B. Osmo 3032)", 15.0, "Kleinmenge reicht"),
    ("Gehäuse", 1, "Schleifpapier", "Koernung 120, 180, 240", "Baumarkt", 4.0, ""),
    ("Gehäuse", 4, "Spanplattenschraube 3 x 16", "Senkkopf, Torx", "Sortiment", 0.05,
     "Halteplatte Lautsprecher; hardware/gehaeuse Blatt 9-11"),
    ("Gehäuse", 2, "Spanplattenschraube 2,5 x 8", "Senkkopf", "Sortiment", 0.05, "Akkuhalter auf den Boden"),
    ("Gehäuse", 4, "Holzschraube 2,5 x 10", "Linsenkopf", "Sortiment", 0.05, "USB-C- und microSD-Breakout auf die Konsolen"),
    ("Gehäuse", 1, "Moosgummi 2 mm, selbstklebend", "EPDM oder Zellkautschuk, ca. 100 x 100 mm", "Baumarkt / Bastelbedarf", 3.0,
     "Ring Ø67/Ø46: dichtet den Lautsprecher, drückt LED-Ring an"),
    ("Gehäuse", 3, "Kabelbinder 2,5 x 100 + Klebesockel", "", "Sortiment", 0.3, "Akkuzelle im Halter sichern, Kabel bündeln"),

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


def md_links(url, db, note):
    parts = []
    if url:
        label = "Suche" if "/w/wholesale-" in url else (
            "AliExpress" if "aliexpress" in url else url.split("/")[2].replace("www.", ""))
        parts.append(f"[{label}]({url})")
    for i, d in enumerate([x.strip() for x in db.split(",") if x.strip()]):
        parts.append(f"[Datenblatt{' ' + str(i + 1) if ',' in db else ''}]({d})")
    if note:
        parts.append(note)
    return " · ".join(parts)


def main():
    rows = pcb_parts() + EXTRA
    order = ["Module", "Trägerplatine", "Peripherie", "Strom", "Gehäuse", "Figuren"]
    rows.sort(key=lambda r: order.index(r[0]))
    header = ["Pos", "Gruppe", "Menge", "Bauteil", "Spezifikation", "Bezug (Beispiel)", "ca. CHF/Stk", "ca. CHF",
              "Hinweis / Ref", "Bestell-Link", "Datenblatt", "Bestellhinweis"]
    table, total, sums = [], 0.0, OrderedDict()
    for i, (grp, qty, name, spec, src, price, note) in enumerate(rows, 1):
        line = qty * price
        total += line
        sums[grp] = sums.get(grp, 0.0) + line
        ref = name.rsplit("(", 1)[-1].rstrip(")") if name.endswith(")") else ""
        url, db, onote = links_for(ref, name)
        table.append([i, grp, qty, name, spec, src, f"{price:.2f}", f"{line:.2f}", note, url, db, onote])

    with open(os.path.join(HW, "stueckliste-box.csv"), "w", newline="", encoding="utf-8") as fh:
        w = csv.writer(fh, delimiter=";")
        w.writerow(header)
        w.writerows(table)
        w.writerow(["", "", "", "Summe", "", "", "", f"{total:.2f}", "grobe Schaetzung", "", "", ""])

    md = ["# Musikbox – komplette Stückliste", "",
          "Erzeugt von `hardware/tools/gen_bom.py` aus `stueckliste.csv` (Trägerplatine) und den Listen im Skript.",
          "Nicht von Hand ändern. Preise sind grobe Schätzungen in CHF (Stand 2026) zur Budgetplanung.",
          "Bestell-Links: konkrete AliExpress-Angebote sind Beispiele vom 1.12.2026 (Angebote verschwinden oft, "
          "Variante und Bewertungen vor dem Kauf prüfen); «Suche» öffnet eine AliExpress-Suche. "
          "Datenblätter liegen in [`datenblaetter/`](datenblaetter/).", "",
          "| Gruppe | ca. CHF |", "|---|---:|"]
    md += [f"| {g} | {v:.0f} |" for g, v in sums.items()]
    md += [f"| **Total** | **{total:.0f}** |", ""]
    for grp in order:
        md += [f"## {grp}", "", "| Pos | Menge | Bauteil | Spezifikation | Bezug (Beispiel) | ca. CHF | Hinweis / Ref | Links |",
               "|---:|---:|---|---|---|---:|---|---|"]
        md += [f"| {r[0]} | {r[2]} | {r[3]} | {r[4]} | {r[5]} | {r[7]} | {r[8]} | {md_links(r[9], r[10], r[11])} |"
               for r in table if r[1] == grp]
        md.append("")
    md += ["## Werkzeug (nicht in der Summe)", "",
           "Lötkolben, Seitenschneider, Abisolierzange, Multimeter, Akkuschrauber oder Ständerbohrmaschine, "
           "Holzbohrer 4/5/6,5/7 mm, Forstnerbohrer 15/16/24/70 mm, Stechbeitel, Zwingen, Feile.", ""]
    with open(os.path.join(HW, "stueckliste-box.md"), "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(md))
    print(f"{len(table)} Positionen, ca. CHF {total:.0f}: " + ", ".join(f"{g} {v:.0f}" for g, v in sums.items()))


if __name__ == "__main__":
    main()

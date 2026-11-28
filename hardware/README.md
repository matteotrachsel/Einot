# Musikbox – Hardware (Trägerplatine für Module)

Fertige Module (ESP32-S3-DevKitC-1, Pololu-Wandler, MAX98357A) stecken auf einer eigenen,
zweilagigen Trägerplatine. PN5180, microSD, LED-Ring, Tasten, Drehgeber und Kopfhörer
hängen an beschrifteten Steckern. Alle Bauteile sind Durchsteckbauteile.

## Dateien

| Datei | Inhalt |
|---|---|
| `kicad/musikbox-traeger.net` | KiCad-Netzliste (52 Bauteile, 36 Netze) |
| `kicad/Musikbox.pretty/ESP32-S3-DevKitC-1_Socket.kicad_mod` | Footprint: zwei Buchsenleisten 1x22, 25,4 mm Reihenabstand |
| `kicad/fp-lib-table` | bindet `Musikbox.pretty` ins Projekt ein |
| `stueckliste.csv` | alle Bauteile der Trägerplatine mit Footprint |
| `verdrahtung.csv` | jeder Stecker: Pin → Netz → Gegenstelle am Kabel |
| `pinbelegung-devkit.csv` | alle 44 DevKit-Pins mit Netz |
| `tools/gen_netlist.py` | einzige Quelle: Bauteile und Netze, erzeugt alles oben |

Die Netzliste ist die Quelle der Wahrheit; einen Schaltplan gibt es nicht. Änderungen in
`tools/gen_netlist.py` machen und neu erzeugen:

```
python3 hardware/tools/gen_netlist.py
```

Das Skript prüft vor dem Schreiben: Jedes Netz hat mindestens zwei Anschlüsse, kein Pad
hängt an zwei Netzen, jede Pad-Nummer existiert im Footprint, und jedes offene Pad ist
ausdrücklich als offen markiert.

## Vor dem Bestellen prüfen

Die Pinfolge dieser Module ist eine Annahme aus den Herstellerangaben und muss am echten
Modul (Beschriftung auf der Platine) bestätigt werden:

| Bauteil | angenommene Reihenfolge Pin 1 → n |
|---|---|
| U2 Pololu S7V8F3 | SHDN, VIN, GND, VOUT |
| U3 Pololu U1V11F5 | SHDN, VIN, GND, VOUT |
| U4 Adafruit MAX98357A | LRC, BCLK, DIN, GAIN, SD, GND, VIN |

Weicht ein Modul ab, die Pin-Nummern in `NETS` anpassen und neu erzeugen. Die DevKit-Pins
folgen der Tabelle J1/J3 von Espressif; Nachbauten vorher damit vergleichen.

## In KiCad öffnen (KiCad 8 oder 9)

1. In KiCad ein neues Projekt `musikbox-traeger` im Ordner `hardware/kicad` anlegen. Die
   dortige `fp-lib-table` lädt die Bibliothek `Musikbox` automatisch.
2. Leiterplatten-Editor öffnen → Datei → Importieren → Netzliste → `musikbox-traeger.net`.
   Footprints über die Referenz (Ref) zuordnen lassen.
3. Platinenumriss auf `Edge.Cuts` zeichnen (etwa 90 × 65 mm), vier M3-Löcher in die Ecken.
4. Platzieren: DevKit mit Antenne über den Rand, Wandler und Verstärker auf die andere
   Seite, Stecker an den Rand.
5. Unterseite als GND-Fläche füllen, Leiterbahnen ziehen (Breiten im Hardware-Dokument).
6. DRC laufen lassen, Gerber und Bohrdaten exportieren, bei JLCPCB/PCBWay/Aisler bestellen.

Die Footprints der Standardbibliotheken (Buchsenleisten, JST-XH, IDC, DIP-14, Axial-
widerstände, Kondensatoren) liegen jeder KiCad-Installation bei. Der Import wurde nicht in
KiCad selbst getestet; meldet KiCad einen fehlenden Footprint, den Namen in
`gen_netlist.py` auf den Namen in der installierten Bibliothek anpassen.

## Inbetriebnahme in Kürze

1. TP5000 auf 3,6 V (LiFePO4) umstellen und ohne Zelle nachmessen.
2. Platine ohne Module an ein Labornetzteil (3,3 V, Strombegrenzung 200 mA) an J1.
3. S7V8F3 stecken: TP2 = 3,3 V. U1V11F5 stecken: TP3 = 0 V, mit GPIO42 auf 3,3 V → 5 V.
4. DevKit stecken (Power-LED vorher auslöten), Schalter J2 aus, über USB flashen.
5. Module einzeln testen, danach Ruhestrom zwischen Akku und J1 messen.

## Firmware-Bezug

`main/Kconfig.projbuild` passt zu dieser Platine: `MB_PWR_5V_ENABLE` = 42,
`MB_SD_CMD` = 41, `MB_HEADPHONE_DETECT_ACTIVE_HIGH` = an.

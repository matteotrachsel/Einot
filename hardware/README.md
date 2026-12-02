# Musikbox – Hardware (Trägerplatine für Module)

Fertige Module (ESP32-S3-DevKitC-1, ESP32-DevKitC V4 für Bluetooth, Pololu-Wandler, MAX98357A)
stecken auf einer eigenen, zweilagigen Trägerplatine (139,5 x 99,5 mm, Version 1.3). Lader, Schutzplatine und DAC
sitzen ebenfalls auf der Platine (Modulplätze, siehe unten). PN5180, microSD, LED-Ring, Tasten,
Drehgeber, Akkuzelle, USB-C-Buchse und Kopfhörerbuchse hängen an beschrifteten Steckern. Alle Bauteile
sind Durchsteckbauteile.

Akku und Laden: Die Zelle hängt direkt an J1 und geht auf die Schutzplatine U8 (B+/B−). Deren P−
ist die Masse der ganzen Box, P+ geht zum Schalter J2 und zum Lader U7 (TP5000, B+/B−). Der Lader
bekommt 5 V über J9 von der USB-C-Buchse an der Rückwand und lädt auch bei ausgeschalteter Box.
Direkt am Plus des Akkuhalters gehört eine fliegende 3-A-Sicherung: Die Zelle liefert im Kurzschluss
30–50 A, und Litzen und J1 liegen vor der Schutzplatine. Vorgecrimpte JST-Kabel haben oft vertauschte
Farben: die Polarität vor dem Stecken messen.

**Modulplätze (U7, U8, U9):** Die Module gibt es in vielen Varianten mit unterschiedlichen Massen und
Pad-Lagen. Deshalb hat jedes einen Umriss im Bestückungsdruck und daneben beschriftete Lötpads
(2,54-mm-Raster). Das Modul mit Schaumklebeband in den Umriss kleben und mit kurzen Drähten an die
gleichnamigen Pads löten. Die Umrisse sind Annahmen (TP5000 26 x 18, Schutzplatine 30 x 10,
GY-PCM5102 33 x 24 mm): grössere Module dürfen über den Rahmen ragen, solange sie keine Pads verdecken.
Der Lader U7 wird beim Laden warm: ihn nicht auf isolierendes Schaumband, sondern auf ein
Wärmeleitpad oder Nylon-Abstandshalter setzen.

Kopfhörer laufen über Bluetooth: Der ESP32-DevKitC (U6) hört am I2S-Bus mit und sendet per A2DP.
Er hängt über den Jumper JP3 an +5V_SW (im Tiefschlaf aus), UART an S3 GPIO47/GPIO2, Reset (EN) an
GPIO48, alle drei über 1 kΩ (R20–R22): So kann der USB-Auto-Reset von U6 den Ausgang des S3 überstimmen,
und kein Board speist das andere über die Signalleitungen, wenn es ausgeschaltet ist. Seine Antenne ragt
über den rechten Rand. Firmware: `bt_bridge/`.

I2S: BCLK, LRCK und DOUT gehen über je 33 Ω (R15–R17, direkt an GPIO4/5/6) auf den Bus zu Verstärker,
Bluetooth-Modul und DAC; die Firmware schaltet die drei Ausgänge zusätzlich auf schwache Treiber. Der
SD-Pin des MAX98357A hängt über 2,2 kΩ (R18) an GPIO7: Laut Datenblatt nötig, sobald der Akku unter 3 V
sinkt und der GPIO noch 3,3 V liefert.

Kabelkopfhörer: Das PCM5102A-Modul (GY-PCM5102, Modulplatz U9) hört ebenfalls am I2S-Bus mit.
Sein Linienausgang (Pads L, G, R) geht über R13/R14 an J8 und von dort zur 3,5-mm-Einbaubuchse in der
Front. R13/R14 sind 0-Ω-Brücken: Das GY-PCM5102 hat schon 470 Ω in Serie (wie das TI-Referenzdesign),
so ist der Pegel derselbe wie an seiner eigenen Buchse. Wer es leiser will, setzt bis 100 Ω ein; die
Lautstärkegrenze für Kopfhörer in der Firmware gilt zusätzlich. Der Schaltkontakt der Buchse liegt über
1 kΩ (R19, ESD-Schutz) zwischen GND und GPIO3 (interner Pull-up, kein externer: im Tiefschlaf fliesst so
kein Strom): ohne Stecker geschlossen, mit Stecker offen. Die Firmware schaltet dann den Lautsprecher ab.

- Am Modul die Lötbrücken setzen: FLT L, DEMP L, **XSMT H** (sonst bleibt der DAC stumm), FMT L.
  Das Pad SCK von U9 liegt an GND (interne PLL). Die Buchse auf dem Modul bleibt unbenutzt.
- Buchse: Stereo-Einbaubuchse mit Gewinde M6 und **isoliertem** Schaltkontakt, der beim Einstecken öffnet
  (z. B. Lumberg 1503 09 oder Cliff FC681374). Eine Buchse, deren Schaltkontakt an der Spitze hängt, geht
  nicht: Sie legt das Audiosignal (±3 V) an GPIO3, sobald Bluetooth ohne Stecker spielt.

## Debuggen und Flashen

| Stecker | Belegung | Zweck |
|---|---|---|
| J10 PROG S3 (2x3) | 1 EN, 2 3V3, 3 TXD0, 4 GND, 5 RXD0, 6 IO0 | ESP-Prog oder USB-Seriell-Adapter am S3 (Log und Flashen ohne den USB des DevKits) |
| J11 PROG BT (2x3) | 1 EN, 2 3V3, 3 TXD0, 4 GND, 5 RXD0, 6 IO0 | dasselbe für das Bluetooth-Modul U6 |
| J12 SIGNALE (1x8) | BCLK, LRCK, DOUT, BT_TX, BT_RX, HP_DET, AMP_EN, GND | Logikanalysator: I2S, UART S3 ↔ U6, Kopfhörer-Erkennung, Verstärker |

- Die Belegung von J10/J11 entspricht dem Programmierstecker des ESP-Prog; Pin 1 ist das quadratische Pad,
  die Belegung steht auch auf der Rückseite. Über Pin 2 die Box **nicht** speisen, er dient dem Adapter
  nur als Pegelreferenz.
- U6 über seinen eigenen USB-Anschluss flashen: vorher JP3 ziehen, sonst speist der USB die ganze
  5-V-Schiene (LED-Ring, PN5180, DAC).
- U1 über seinen USB-Anschluss nur bei ausgeschaltetem J2: Sonst arbeitet der 3,3-V-Regler des DevKits
  gegen den S7V8F3. Mit eingeschalteter Box über J10 flashen.
- Bei ESP32-S3-DevKitC-1 v1.0 und manchen Nachbauten hängt die RGB-LED an GPIO48 (hier BT_EN). Die
  Platine ist für v1.1 (LED an GPIO38) bzw. das Waveshare-Board ausgelegt.

## Dateien

| Datei | Inhalt |
|---|---|
| `kicad/musikbox-traeger.net` | KiCad-Netzliste (72 Bauteile, 59 Netze) |
| `kicad/Musikbox.pretty/ESP32-S3-DevKitC-1_Socket.kicad_mod` | Footprint: zwei Buchsenleisten 1x22, 22,86 mm Reihenabstand (aus der Massdatei von Espressif, v1.1) |
| `kicad/Musikbox.pretty/ESP32-DevKitC-V4_Socket.kicad_mod` | Footprint Bluetooth-Modul: zwei Buchsenleisten 1x19, 25,4 mm (am Board nachmessen) |
| `kicad/Musikbox.pretty/Modul_*.kicad_mod` | Modulplätze für Lader, Schutzplatine und DAC: Umriss + beschriftete Lötpads |
| `kicad/fp-lib-table` | bindet `Musikbox.pretty` ins Projekt ein |
| `stueckliste.csv` | alle Bauteile der Trägerplatine mit Footprint |
| `kicad/fertigung/musikbox-traeger-bom-jlc.csv`, `-cpl-jlc.csv` | BOM und Bestückungsliste im JLCPCB-Format für die Bestückungs-DFM bzw. Bestellung mit Bestückung (`tools/gen_jlc_assembly.py`). LCSC-Nummern eingetragen (in `gen_jlc_assembly.py` gepflegt), ausser U1/U6: zwei Buchsenleisten in einem Footprint, die von Hand einlöten |
| `stueckliste-box.md`, `.csv` | komplette Einkaufsliste der ganzen Box mit Preisschätzung, Bestell-Links (AliExpress, Pololu, Adafruit) und Datenblättern (`tools/gen_bom.py`, Links in dessen `LINKS`) |
| `datenblaetter/` | Datenblätter der Module und ICs (PDF), Quellen in `datenblaetter/README.md` |
| `gehaeuse/` | Holzgehäuse: 3D-Ansicht, OpenSCAD, Zuschnitt, Bohrschablonen (`gehaeuse/gen_gehaeuse.py`) |
| `verdrahtung.csv` | jeder Stecker: Pin → Netz → Gegenstelle am Kabel |
| `pinbelegung-devkit.csv` | alle Pins beider DevKits mit Netz |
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
| U2 Pololu S7V8F3 | SHDN, VIN, GND, VOUT (**unbedingt prüfen**: falsch herum liegt der Akku am 3,3-V-Ausgang) |
| U1 ESP32-S3-DevKitC-1 | Reihenabstand 22,86 mm (Espressif v1.1); Nachbauten mit 25,4 mm passen nicht |
| U3 Pololu U1V11F5 | SHDN, VIN, GND, VOUT |
| U4 Adafruit MAX98357A | LRC, BCLK, DIN, GAIN, SD, GND, VIN |
| U7, U8, U9 (Modulplätze) | keine Annahme nötig: Drähte nach der Beschriftung von Modul und Pad |

Weicht ein Modul ab, die Pin-Nummern in `NETS` anpassen und neu erzeugen. Die DevKit-Pins
folgen der Tabelle J1/J3 von Espressif; Nachbauten vorher damit vergleichen.

## Alles auf einmal bauen (Windows, KiCad 9)

Im Repo-Ordner in PowerShell:

```
powershell -ExecutionPolicy Bypass -File hardware\tools\build_all.ps1
```

Das Skript nutzt das Python und `kicad-cli` aus der KiCad-Installation und erzeugt:

| Ergebnis | Datei |
|---|---|
| Schaltplan mit eigener Symbolbibliothek | `kicad/musikbox-traeger.kicad_sch`, `kicad/Musikbox.kicad_sym` |
| Projekt mit Netzklassen und Fertigungsregeln (0,2 mm, Vias 0,6/0,3) | `kicad/musikbox-traeger.kicad_pro` |
| Platine 100 × 80 mm: platziert, Umriss, M3-Löcher, GND-Flächen, Antennen-Sperrfläche | `kicad/musikbox-traeger.kicad_pcb` |
| ERC, DRC, Schaltplan- und Platinen-PDF | `kicad/reports/` |
| Gerber und Bohrdaten als ZIP | `kicad/fertigung/musikbox-traeger-gerber.zip` |

Ohne Leiterbahnen ist die Platine noch nicht bestellbar. Zwei Wege:

- **Autorouter:** Java 21 installieren, `freerouting.jar` von
  https://github.com/freerouting/freerouting/releases nach `hardware/tools/` legen und
  das Skript mit `-Route` starten.
- **Von Hand:** Platine in KiCad öffnen und die Luftlinien routen (Netzklasse Power 0,8 mm,
  Signale 0,3 mm), danach das Skript ohne `-Route` erneut laufen lassen, damit DRC und
  Gerber neu entstehen. Achtung: `build_pcb.py place` überschreibt die Platine; nach dem
  Routen von Hand nur noch DRC und Export aus KiCad selbst starten.

Vor dem Bestellen muss der DRC ohne Fehler durchlaufen.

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

1. TP5000 auf 3,6 V (LiFePO4) umstellen und ohne Zelle nachmessen (5 V an IN+/IN−, Spannung an B+).
2. Schutzplatine U8 und Lader U7 aufkleben und verdrahten, sonst nichts stecken. Labornetzteil
   (3,3 V, Strombegrenzung 200 mA) an J1, Schalter J2 ein: Strom nahe 0, an P+ (J2) liegen 3,3 V.
3. S7V8F3 stecken: TP2 = 3,3 V. U1V11F5 stecken: TP3 = 0 V, mit GPIO42 auf 3,3 V → 5 V.
4. DevKit stecken (Power-LED vorher auslöten), Schalter J2 aus, über USB flashen.
5. Module einzeln testen, danach Ruhestrom zwischen Akku und J1 messen.

## Firmware-Bezug

`main/Kconfig.projbuild` passt zu dieser Platine: `MB_PWR_5V_ENABLE` = 42,
`MB_SD_CMD` = 41, `MB_BT_EN` = 48, `MB_BT_UART_TX` = 47, `MB_BT_UART_RX` = 2.

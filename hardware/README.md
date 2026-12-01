# Musikbox – Hardware (Trägerplatine für Module)

Fertige Module (ESP32-S3-DevKitC-1, ESP32-DevKitC V4 für Bluetooth, Pololu-Wandler, MAX98357A)
stecken auf einer eigenen, zweilagigen Trägerplatine (99,5 x 99,5 mm). PN5180, microSD, LED-Ring,
Tasten und Drehgeber hängen an beschrifteten Steckern. Alle Bauteile sind Durchsteckbauteile.

Kopfhörer laufen über Bluetooth: Der ESP32-DevKitC (U6) hört am I2S-Bus mit und sendet per A2DP.
Er hängt an +5V_SW (im Tiefschlaf aus), UART an S3 GPIO47/GPIO2, Reset (EN) an GPIO48.
Seine Antenne ragt über den rechten Rand. Firmware: `bt_bridge/`.

Kabelkopfhörer: Ein PCM5102A-Modul (GY-PCM5102, am Kabel an J8) hört ebenfalls am I2S-Bus mit.
Sein Linienausgang kommt über J9 zurück auf die Platine, geht über je 220 Ω (R13/R14, begrenzt
Pegel und Strom) an J10 und von dort zur 3,5-mm-Einbaubuchse in der Front. Der Schaltkontakt der
Buchse liegt zwischen GND und GPIO3 (interner Pull-up, kein externer: im Tiefschlaf fliesst so kein
Strom): ohne Stecker geschlossen, mit Stecker offen. Die Firmware schaltet dann den Lautsprecher ab.

- Am Modul die Lötbrücken setzen: FLT L, DEMP L, **XSMT H** (sonst bleibt der DAC stumm), FMT L.
  SCK liegt über J8.6 an GND (interne PLL). Die Buchse auf dem Modul bleibt unbenutzt.
- Buchse: Stereo-Einbaubuchse mit Gewinde M6 und isoliertem Schaltkontakt, der beim Einstecken öffnet.
  Hat die Buchse nur einen Schaltkontakt an der Spitze (öffnet ebenfalls beim Einstecken), diesen
  Kontakt an J10.4 legen: ohne Stecker zieht der DAC-Ausgang (0 V Gleichspannung) GPIO3 über 220 Ω auf LOW.

## Dateien

| Datei | Inhalt |
|---|---|
| `kicad/musikbox-traeger.net` | KiCad-Netzliste (53 Bauteile, 39 Netze) |
| `kicad/Musikbox.pretty/ESP32-S3-DevKitC-1_Socket.kicad_mod` | Footprint: zwei Buchsenleisten 1x22, 25,4 mm Reihenabstand |
| `kicad/Musikbox.pretty/ESP32-DevKitC-V4_Socket.kicad_mod` | Footprint Bluetooth-Modul: zwei Buchsenleisten 1x19, 25,4 mm (am Board nachmessen) |
| `kicad/fp-lib-table` | bindet `Musikbox.pretty` ins Projekt ein |
| `stueckliste.csv` | alle Bauteile der Trägerplatine mit Footprint |
| `kicad/fertigung/musikbox-traeger-bom-jlc.csv`, `-cpl-jlc.csv` | BOM und Bestückungsliste im JLCPCB-Format für die Bestückungs-DFM bzw. Bestellung mit Bestückung (`tools/gen_jlc_assembly.py`). LCSC-Nummern eingetragen (in `gen_jlc_assembly.py` gepflegt), ausser U1/U6: zwei Buchsenleisten in einem Footprint, die von Hand einlöten |
| `stueckliste-box.md`, `.csv` | komplette Einkaufsliste der ganzen Box mit Preisschätzung (`tools/gen_bom.py`) |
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
| U2 Pololu S7V8F3 | SHDN, VIN, GND, VOUT |
| U3 Pololu U1V11F5 | SHDN, VIN, GND, VOUT |
| U4 Adafruit MAX98357A | LRC, BCLK, DIN, GAIN, SD, GND, VIN |
| J8 GY-PCM5102 (Kabel, frei belegbar) | VIN, GND, LCK, DIN, BCK, SCK |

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

1. TP5000 auf 3,6 V (LiFePO4) umstellen und ohne Zelle nachmessen.
2. Platine ohne Module an ein Labornetzteil (3,3 V, Strombegrenzung 200 mA) an J1.
3. S7V8F3 stecken: TP2 = 3,3 V. U1V11F5 stecken: TP3 = 0 V, mit GPIO42 auf 3,3 V → 5 V.
4. DevKit stecken (Power-LED vorher auslöten), Schalter J2 aus, über USB flashen.
5. Module einzeln testen, danach Ruhestrom zwischen Akku und J1 messen.

## Firmware-Bezug

`main/Kconfig.projbuild` passt zu dieser Platine: `MB_PWR_5V_ENABLE` = 42,
`MB_SD_CMD` = 41, `MB_BT_EN` = 48, `MB_BT_UART_TX` = 47, `MB_BT_UART_RX` = 2.

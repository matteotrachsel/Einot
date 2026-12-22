# Holzgehäuse

Würfel 170 x 170 x 140 mm aus 9-mm-Birke-Multiplex. Alle Masse und Bohrungen stehen nur in
[`gen_gehaeuse.py`](gen_gehaeuse.py); alles andere in diesem Ordner wird daraus erzeugt:

```powershell
& "C:/Program Files/KiCad/10.0/bin/python.exe" hardware/gehaeuse/gen_gehaeuse.py
```

(jedes Python 3 geht, nur Standardbibliothek). Danach die Fertigungszeichnungen:

```powershell
python hardware/gehaeuse/gen_zeichnung.py
```

| Datei | Inhalt |
|---|---|
| `musikbox-gehaeuse.html` | 3D-Ansicht im Browser: drehen, auseinanderziehen, Wände durchsichtig, Teil antippen = Name. Lokal geöffnet auch „Als STL speichern“. Braucht Internet (three.js vom CDN) |
| `musikbox-gehaeuse.scad` | OpenSCAD-Modell, Parameter `explode`, `innenleben`, `figur` |
| `zuschnitt.csv` | Zuschnittliste |
| `schablonen/*.svg` | Bohrschablonen 1:1, Ansicht von aussen. In 100 % drucken, Balken = 50 mm nachmessen |
| `gen_modell3d.py` | **Komplettes CAD-Modell** als STEP: Gehäuse, Trägerplatine mit allen THT-Teilen (Lage aus dem KiCad-Board), Module, Einbauteile und alle Kabel. `pip install build123d`, dann `python gen_modell3d.py ziel.step --check`; `--check` sucht Durchdringungen und Kabel, die irgendwo anstossen. Kabelwege, Litzenfarben und die vereinfachten Modulkörper stehen nur hier. Die STEP-Datei (ca. 50 MB) ist nicht eingecheckt |
| `viewer_template.html` | Vorlage der 3D-Ansicht (von Hand änderbar) |
| `zeichnungen/fertigungszeichnung-gehaeuse.pdf` | **Fertigungszeichnung**, 11 Blätter A3 quer: Zusammenbau mit Stückliste und Eckdetail, Front, Rückwand, Seiten + Eckleisten, Deckel, Boden (je mit Bearbeitungstabelle und Toleranzen), Toleranzen/Passungen/Prüfplan, Fertigungs- und Montageablauf, Einbau der Bauteile (Schnitte Front/Deckel und Rückwand/Boden), Hilfsteile mit Befestigungsliste |
| `zeichnungen/*.svg`, `fertigungszeichnung.html` | dieselben Blätter einzeln bzw. zum Drucken aus dem Browser (A3 quer, 100 %) – das PDF wird daraus erzeugt |

Die komplette Einkaufsliste für die ganze Box steht in [`../stueckliste-box.md`](../stueckliste-box.md).

## Aufbau

| Seite | Was |
|---|---|
| Deckel | Mulde Ø70 x 2 mm für die Figur, darunter der PN5180 auf 10-mm-Abstandshaltern. Drei Arcade-Taster 24 mm (Zurück, Play, Vor), Drehgeber für die Lautstärke (Körper in Ansenkung Ø20 x 6), Tastermuttern in Ansenkungen Ø34 x 3 |
| Front | Lautsprecher 50 mm und LED-Ring in einer Tasche Ø67 x 4,5 hinter einem Lochgitter (Ø4, Raster 6,5 mm), darum der LED-Ring hinter 24 Lichtlöchern Ø5; links über dem Akkuhalter die Kopfhörerbuchse 3,5 mm (Ø6,2, innen Ø14 x 5 angesenkt), Kabel zu J8 auf der Platine |
| Rückwand | USB-C zum Laden, microSD-Schlitz (optional), Ein/Aus-Kippschalter |
| Boden | eingelegt mit 0,5 mm Luft je Seite, 4 Schrauben in die Eckleisten. Darauf Trägerplatine 139,5 x 99,5 mm (Bolzen M3 x 10, mit Lader, Schutzplatine und DAC; 4 mm Luft zu den hinteren Eckleisten) und der Akku 4 mm hinter der Front |
| Ecken | Front und Rückwand haben innen an beiden senkrechten Kanten einen Falz 9 x 4,5; die Seiten (161 lang) stecken darin. Dazu 4 Buche-Leisten 12 x 12 mit Fase 1 x 45 in den Ecken: steifen aus und halten die Bodenschrauben |

**Passgenau bauen:** Wände im selben Anschlag auf Höhe schneiden, Falzbreite auf die gemessene Dicke der Seiten
einstellen, Deckel und Boden erst nach dem Verleimen des Rahmens nach Ist-Mass zuschneiden, Eckleisten mit dem
eingelegten Boden als Anschlag einleimen. Details auf Blatt 7 und 8. Weicht die Plattendicke mehr als 0,1 mm von
9,0 ab: `T` in `gen_gehaeuse.py` setzen und beide Skripte neu laufen lassen.

**Warum Absenkungen innen:** Drehgeber (EC11) und Kippschalter haben zu kurze Gewinde für 9 mm Holz,
USB-C-Stecker und microSD-Karte reichen nicht durch 9 mm bis in die Buchse. An diesen Stellen wird das
Holz von innen auf 3–4 mm ausgenommen (Forstnerbohrer bzw. Oberfräse). In den Schablonen sind diese
Taschen rot gestrichelt.

**Befestigung der Bauteile** (Blatt 9–11): Lautsprecher und LED-Ring liegen zusammen in einer Tasche Ø67 × 4,5
innen in der Front und werden von einer Halteplatte (72 × 72, Multiplex) über einen Moosgummi-Ring angedrückt,
4 Schrauben 3 × 16, kein Heisskleber. Die Platte hat innen an der Unterkante eine Fase 4 × 45°, sonst stösst
sie an die Akkuzelle. Taster, Drehgeber, Klinke und Kippschalter sitzen mit ihrer Mutter in
Ansenkungen von innen (Ø34 × 3, Ø20 × 6, Ø14 × 5, Ø16 × 6), damit die Gewinde durchreichen. USB-C- und
microSD-Breakout liegen waagrecht auf je einer geleimten Konsole 26 × 14 × 9, die Buchse stösst an den Grund der
Tasche in der Rückwand.

**Funkmodule:** Beide ESP32-Antennen sitzen hinter Holz, nicht hinter Metall. Der Akkuhalter liegt
vorne unter dem Lautsprecher, weit weg vom PN5180.

## Vor dem Bau nachmessen

- **PN5180-Modul:** Im Modell ist es 85 x 60 mm gross. Die Abstandshalter stehen 4 mm vom Rand.
- **Lautsprecher:** Der Korb muss in den LED-Ring passen (innen 52,3 mm) und darf höchstens etwa 30 mm tief sein.
- **LED-Ring:** Die Lichtlöcher liegen auf einem Kreis Ø59 (Adafruit #1586). Nachbauten können abweichen.
- **Arcade-Taster:** Das Gewinde muss mit Mutter durch 9 mm Holz reichen.

Andere Masse: Werte oben in `gen_gehaeuse.py` ändern und neu erzeugen.

Das OpenSCAD-Modell ist erzeugt, aber noch nicht in OpenSCAD geöffnet worden.

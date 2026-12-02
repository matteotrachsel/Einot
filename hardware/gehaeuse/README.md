# Holzgehäuse

Würfel 170 x 170 x 140 mm aus 9-mm-Birke-Multiplex. Alle Masse und Bohrungen stehen nur in
[`gen_gehaeuse.py`](gen_gehaeuse.py); alles andere in diesem Ordner wird daraus erzeugt:

```powershell
& "C:/Program Files/KiCad/10.0/bin/python.exe" hardware/gehaeuse/gen_gehaeuse.py
```

(jedes Python 3 geht, nur Standardbibliothek)

| Datei | Inhalt |
|---|---|
| `musikbox-gehaeuse.html` | 3D-Ansicht im Browser: drehen, auseinanderziehen, Wände durchsichtig, Teil antippen = Name. Lokal geöffnet auch „Als STL speichern“. Braucht Internet (three.js vom CDN) |
| `musikbox-gehaeuse.scad` | OpenSCAD-Modell, Parameter `explode`, `innenleben`, `figur` |
| `zuschnitt.csv` | Zuschnittliste |
| `schablonen/*.svg` | Bohrschablonen 1:1, Ansicht von aussen. In 100 % drucken, Balken = 50 mm nachmessen |
| `viewer_template.html` | Vorlage der 3D-Ansicht (von Hand änderbar) |

Die komplette Einkaufsliste für die ganze Box steht in [`../stueckliste-box.md`](../stueckliste-box.md).

## Aufbau

| Seite | Was |
|---|---|
| Deckel | Mulde Ø70 x 2 mm für die Figur, darunter der PN5180 auf 10-mm-Abstandshaltern. Drei Arcade-Taster 24 mm (Zurück, Play, Vor), Drehgeber für die Lautstärke |
| Front | Lautsprecher 50 mm hinter einem Lochgitter (Ø4, Raster 6,5 mm), darum der LED-Ring hinter 24 Lichtlöchern Ø5; links über dem Akkuhalter die Kopfhörerbuchse 3,5 mm (Ø6,2, innen Ø14 x 5 angesenkt), Kabel zu J8 auf der Platine |
| Rückwand | USB-C zum Laden, microSD-Schlitz (optional), Ein/Aus-Kippschalter |
| Boden | eingelegt, 4 Schrauben in die Eckleisten. Darauf Trägerplatine 139,5 x 99,5 mm (Bolzen M3 x 10, mit Lader, Schutzplatine und DAC; 4 mm Luft zu den hinteren Eckleisten) und der Akku 4 mm hinter der Front |
| Ecken | 4 Leisten 12 x 12 mm verleimt: steifen die Stumpfstösse aus und halten die Bodenschrauben |

**Warum Absenkungen innen:** Drehgeber (EC11) und Kippschalter haben zu kurze Gewinde für 9 mm Holz,
USB-C-Stecker und microSD-Karte reichen nicht durch 9 mm bis in die Buchse. An diesen Stellen wird das
Holz von innen auf 3–4 mm ausgenommen (Forstnerbohrer bzw. Oberfräse). In den Schablonen sind diese
Taschen rot gestrichelt.

**Funkmodule:** Beide ESP32-Antennen sitzen hinter Holz, nicht hinter Metall. Der Akkuhalter liegt
vorne unter dem Lautsprecher, weit weg vom PN5180.

## Vor dem Bau nachmessen

- **PN5180-Modul:** Im Modell ist es 85 x 60 mm gross. Die Abstandshalter stehen 4 mm vom Rand.
- **Lautsprecher:** Der Korb muss in den LED-Ring passen (innen 52,3 mm) und darf höchstens etwa 30 mm tief sein.
- **LED-Ring:** Die Lichtlöcher liegen auf einem Kreis Ø59 (Adafruit #1586). Nachbauten können abweichen.
- **Arcade-Taster:** Das Gewinde muss mit Mutter durch 9 mm Holz reichen.

Andere Masse: Werte oben in `gen_gehaeuse.py` ändern und neu erzeugen.

Das OpenSCAD-Modell ist erzeugt, aber noch nicht in OpenSCAD geöffnet worden.

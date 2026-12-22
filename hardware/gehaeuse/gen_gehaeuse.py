#!/usr/bin/env python3
"""Holzgehaeuse der Musikbox: einzige Quelle fuer Masse, Bohrungen und Innenleben.

Erzeugt (alles neben diesem Skript):
  musikbox-gehaeuse.html   3D-Ansicht im Browser (three.js), mit Zuschnitt- und Bohrliste
  musikbox-gehaeuse.scad   OpenSCAD-Modell (Platten mit Bohrungen + Innenleben), Parameter "explode"
  zuschnitt.csv            Zuschnittliste Holz
  schablonen/*.svg         Bohrschablonen 1:1 (in Originalgroesse drucken, "100 %")

Nur Python-Standardbibliothek. Aufruf:  python gen_gehaeuse.py

Koordinaten: x = links -> rechts, y = vorne -> hinten, z = unten -> oben, Ursprung in der Mitte
der Bodenflaeche, Masse in mm. Jede Platte hat ein lokales System (u nach rechts, v nach oben),
so wie man sie VON AUSSEN sieht; die Dicke geht von der Aussenflaeche nach innen.
"""
import csv
import json
import math
import os

HERE = os.path.dirname(os.path.abspath(__file__))
PCB_DIR = os.path.join(HERE, "..", "tools")

# ---------------------------------------------------------------- Hauptmasse
W, D, H = 170.0, 170.0, 140.0     # aussen: Breite, Tiefe, Hoehe
T = 9.0                           # Birke-Multiplex 9 mm, alle Platten
POST = 12.0                       # Eckleisten 12 x 12 innen in den vier senkrechten Ecken
XI, YI = W / 2 - T, D / 2 - T     # Innenmass halbe Breite / Tiefe (76)
Z_TOP_IN = H - T                  # Unterseite Deckel (131)
# Eckverbindung: Front und Rueckwand haben innen an beiden senkrechten Kanten einen Falz (Breite = Plattendicke,
# Tiefe = halbe Dicke); die Seiten stecken darin. Das richtet die Ecken beim Verleimen von selbst aus.
FALZ_B, FALZ_T = T, T / 2         # Falzbreite (= Ist-Dicke der Seiten), Falztiefe
SIDE_L = D - 2 * (T - FALZ_T)     # Laenge der Seiten (161)
BODEN_LUFT = 0.5                  # Luft je Seite zwischen Boden und Waenden
PN_SCREW = (1.8, 7.0)             # Vorbohrung PN5180-Schrauben im Deckel (Ø, Tiefe)

# Traegerplatine (139,5 x 99,5, mit Lader, Schutzplatine und DAC) liegt auf 10-mm-Abstandsbolzen auf dem Boden.
# Platinenkoordinaten (KiCad: x rechts von PCB_X0 bis PCB_X1, y nach unten) -> Box: x = PX + bx, y = PY - by
PCB_X0, PCB_X1, PCB_H = -40.0, 99.5, 99.5
PCB_HOLES = ((-36.0, 4.0), (96.0, 4.0), (-36.0, 95.5), (96.0, 95.5))
# Linke Kante bei x = -72; hintere Kante 4 mm vor den Eckleisten (y = 64); Antenne von U6 (ca. 7,5 mm ueber Pin 1
# hinaus, Platinen-x 104,8) endet 3,2 mm vor der rechten Wand
PX, PY = -32.0, 60.0
U6_END = 104.8
PCB_Z = T + 10.0                  # Unterseite Platine

# Lage der Bedienelemente
SPOT = (0.0, 18.0)                # Figurenplatz auf dem Deckel (Mitte), PN5180 darunter
SPOT_D, SPOT_DEPTH = 70.0, 2.0    # Mulde fuer die Figur
BTN_Y, BTN_DX, BTN_D = -52.0, 45.0, 24.0   # drei Arcade-Taster 24 mm: Zurueck, Play, Vor
KNOB = (55.0, 55.0)               # Drehgeber EC11 (Lautstaerke)
SPK_Z = 68.0                      # Mitte Lautsprecher + LED-Ring auf der Front
SPK_FRAME = 50.0                  # Korbdurchmesser Lautsprecher (muss in den LED-Ring passen, < 52 mm)
RING_OD, RING_ID, RING_LED_R = 65.6, 52.3, 29.5   # WS2812-Ring 24 LEDs (Adafruit #1586)
PN5180 = (85.0, 60.0)             # Leiterplatte PN5180-Modul (am Modul nachmessen)
JACK = (-55.0, 45.0)              # Kopfhoererbuchse 3,5 mm auf der Front (x, z): links, ueber dem Akkuhalter, nahe J8

# Befestigung der Bauteile (Blatt 9-11 der Fertigungszeichnung)
# Lautsprecher + LED-Ring liegen in einer Tasche innen in der Front, darueber Moosgummi-Ring und eine Halteplatte
# aus Multiplex, die mit 4 Schrauben an die Front geschraubt wird.
SPK_POCKET = (67.0, 4.5)          # Tasche Ø, Tiefe: LED-Ring (1,6 + LEDs 1,6) und Lautsprecherrand (3) liegen 1,3/1,5 tiefer
                                  # als die Innenflaeche; der Moosgummi (2) wird darauf um ca. 0,5 zusammengedrueckt
FOAM = (67.0, 46.0, 2.0)          # Moosgummi-Ring aussen, innen, Dicke
HP = 72.0                         # Halteplatte HP x HP x T, Mittelloch Ø46, Unterkante ueber dem Akkuhalter
HP_HOLE = 46.0
HP_SCREW = 29.0                   # Schrauben 3 x 16 bei (±29, ±29) um die Lautsprechermitte (Koepfe frei von der Fase)
HP_FASE = 4.0                     # Fase 4 x 45 Grad innen an der Unterkante: die Zelle (Oberkante z = 37) ragt hoeher
                                  # als der Akkuhalter und stiesse sonst an; so bleiben rund 1 mm Luft
SCREW_PILOT = (2.0, 6.0)          # Vorbohrung fuer Spanplattenschrauben 3 x 16 in 9-mm-Platten (Ø, Tiefe)
BTN_NUT = (34.0, 3.0)             # Ansenkung innen fuer die Muttern der Arcade-Taster
KONSOLE = (26.0, 14.0)            # Konsole fuer USB-C- und microSD-Breakout: Breite (x), Tiefe (y), Hoehe = T.
                                  # Die Buchsen sitzen an der Platinenkante (Stecker/Karte parallel zur Platine), darum
                                  # liegen beide Breakouts waagrecht auf je einer Konsole, die innen an die Rueckwand
                                  # geleimt wird; die Buchsenoeffnung stoesst an den Grund der Tasche.
KNOB_POCKET = (20.0, 6.0)         # Ansenkung innen fuer den Drehgeberkoerper (12 x 13, Diagonale 17,7)

# Gummifuesse Ø15 unter dem Boden (x, y): frei von den Bodenschrauben und den Senkungen der Platinenbolzen
FEET = ((-66.0, 45.0), (66.0, 45.0), (-66.0, -50.0), (66.0, -50.0))

# Rueckwand (x in Box-Koordinaten, z Hoehe)
USB = (50.0, 25.0)
SD = (50.0, 55.0)
SWITCH = (-40.0, 100.0)
SD_POCKET = (26.5, 14.0)          # Tasche innen: microSD-Breakout ist 25,4 breit und taucht 6 mm ein
USB_BOARD_TOP = USB[1] - 1.6      # Oberseite USB-Breakout: Buchse 3,2 hoch, mittig auf dem Schlitz
SD_BOARD_TOP = SD[1] - 0.9        # Oberseite microSD-Breakout: Kartenmitte ca. 0,9 ueber der Platine


# ---------------------------------------------------------------- Platten
def vsub(a, b):
    return [a[i] - b[i] for i in range(3)]


def vdot(a, b):
    return sum(a[i] * b[i] for i in range(3))


def vcross(a, b):
    return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]


class Panel:
    def __init__(self, key, name, w, h, origin, U, V, note=""):
        self.key, self.name, self.w, self.h = key, name, w, h
        self.origin, self.U, self.V = origin, U, V
        self.N = vcross(U, V)            # zeigt nach aussen
        self.note = note
        self.features = []

    def local(self, p):
        d = vsub(p, self.origin)
        return round(vdot(d, self.U), 3), round(vdot(d, self.V), 3)

    def hole(self, p, d, label, pocket=None):
        """Rundes Loch an Weltpunkt p. pocket=None: durchgehend; sonst ("aussen"|"innen", tiefe)."""
        u, v = self.local(p)
        f = {"type": "circle", "u": u, "v": v, "d": d, "label": label}
        if pocket:
            f["pocket"], f["depth"] = pocket
        self.features.append(f)

    def slot(self, p, w, h, r, label, pocket=None):
        u, v = self.local(p)
        f = {"type": "rect", "u": u, "v": v, "w": w, "h": h, "r": r, "label": label}
        if pocket:
            f["pocket"], f["depth"] = pocket
        self.features.append(f)

    def falz(self, edge, w, depth, label):
        """Falz entlang einer senkrechten Kante (edge "links"|"rechts", lokal), von innen ausgenommen."""
        self.features.append({"type": "falz", "edge": edge, "w": w, "h": self.h, "depth": depth,
                              "pocket": "innen", "u": w / 2 if edge == "links" else self.w - w / 2,
                              "v": self.h / 2, "label": label})

    def data(self):
        return {"key": self.key, "name": self.name, "w": self.w, "h": self.h, "t": T,
                "origin": self.origin, "U": self.U, "V": self.V, "N": self.N,
                "features": self.features, "note": self.note}


def build_panels():
    hw = H - T   # Wandhoehe: Deckel liegt oben auf
    top = Panel("deckel", "Deckel", W, D, [-W / 2, -D / 2, H], [1, 0, 0], [0, 1, 0],
                "aufgeleimt; zuletzt auf Ist-Aussenmass des Rahmens zuschneiden; obere Kante R6")
    front = Panel("front", "Front", W, hw, [-W / 2, -D / 2, 0], [1, 0, 0], [0, 0, 1],
                  "volle Breite, innen Falz an beiden senkrechten Kanten")
    back = Panel("rueck", "Rückwand", W, hw, [W / 2, D / 2, 0], [-1, 0, 0], [0, 0, 1],
                 "volle Breite, innen Falz an beiden senkrechten Kanten")
    r = T - FALZ_T                   # Restdicke von Front/Rueckwand am Falz
    left = Panel("links", "Seite links", SIDE_L, hw, [-W / 2, D / 2 - r, 0], [0, -1, 0], [0, 0, 1],
                 "steckt in den Falzen von Front und Rueckwand")
    right = Panel("rechts", "Seite rechts", SIDE_L, hw, [W / 2, -D / 2 + r, 0], [0, 1, 0], [0, 0, 1],
                  "steckt in den Falzen von Front und Rueckwand")
    g = BODEN_LUFT
    bottom = Panel("boden", "Boden", 2 * (XI - g), 2 * (YI - g), [-XI + g, YI - g, 0], [1, 0, 0], [0, -1, 0],
                   "eingelegt (Ist-Innenmass minus 1 mm), 4 Schrauben in die Eckleisten; abnehmbar")
    for p in (front, back):
        for edge in ("links", "rechts"):
            p.falz(edge, FALZ_B, FALZ_T, f"Falz {FALZ_B:g} x {FALZ_T:g}".replace(".", ","))

    # Deckel: Figurenmulde, drei Taster, Drehgeber
    top.hole([SPOT[0], SPOT[1], H], SPOT_D, "Mulde Figur Ø70, 2 tief (Forstner)", ("aussen", SPOT_DEPTH))
    for dx, name in ((-BTN_DX, "Zurück"), (0.0, "Play"), (BTN_DX, "Vor")):
        top.hole([dx, BTN_Y, H], BTN_D, f"Taster {name} Ø24")
    for dx in (-BTN_DX, 0.0, BTN_DX):
        top.hole([dx, BTN_Y, H], BTN_NUT[0], f"Ansenkung Mutter Ø{BTN_NUT[0]:g}, {BTN_NUT[1]:g} tief", ("innen", BTN_NUT[1]))
    top.hole([KNOB[0], KNOB[1], H], 7.0, "Drehgeber Ø7")
    top.hole([KNOB[0], KNOB[1], H], KNOB_POCKET[0], f"Ansenkung innen Ø{KNOB_POCKET[0]:g}, {KNOB_POCKET[1]:g} tief",
             ("innen", KNOB_POCKET[1]))
    # PN5180 auf Distanzhuelsen: Spanplattenschraube 2,5 x 18 durch Modul und Huelse in den Deckel
    for sx in (-1, 1):
        for sy in (-1, 1):
            top.hole([SPOT[0] + sx * (PN5180[0] / 2 - 4), SPOT[1] + sy * (PN5180[1] / 2 - 4), H], PN_SCREW[0],
                     f"Vorbohrung PN5180 Ø{PN_SCREW[0]:g}, {PN_SCREW[1]:g} tief".replace(".", ","),
                     ("innen", PN_SCREW[1]))

    # Front: Lautsprechergitter + 24 Lichtloecher fuer den LED-Ring
    pitch, hole_d, r_max = 6.5, 4.0, 22.0
    n = int(r_max / pitch) + 2
    for row in range(-n, n + 1):
        zc = row * pitch * math.sqrt(3) / 2
        off = pitch / 2 if row % 2 else 0.0
        for col in range(-n - 1, n + 2):
            xc = col * pitch + off
            if math.hypot(xc, zc) + hole_d / 2 <= r_max + 0.01:
                front.hole([xc, -D / 2, SPK_Z + zc], hole_d, "Gitter Ø4")
    for i in range(24):
        a = math.radians(i * 15 + 7.5)
        front.hole([RING_LED_R * math.cos(a), -D / 2, SPK_Z + RING_LED_R * math.sin(a)], 5.0, "LED Ø5")

    # Tasche fuer LED-Ring + Lautsprecher und Vorbohrungen fuer die Halteplatte
    front.hole([0, -D / 2, SPK_Z], SPK_POCKET[0], "Tasche LED-Ring Ø67, 4,5 tief", ("innen", SPK_POCKET[1]))
    for sx in (-1, 1):
        for sz in (-1, 1):
            front.hole([sx * HP_SCREW, -D / 2, SPK_Z + sz * HP_SCREW], SCREW_PILOT[0],
                       "Vorbohrung Halteplatte Ø2, 6 tief", ("innen", SCREW_PILOT[1]))

    # Front links, ueber dem Akkuhalter: Kopfhoererbuchse. Innen angesenkt, damit das M6-Gewinde der Buchse durchreicht.
    front.hole([JACK[0], -D / 2, JACK[1]], 6.2, "Klinke 3,5 mm Ø6,2")
    front.hole([JACK[0], -D / 2, JACK[1]], 14.0, "Ansenkung innen Ø14, 5 tief", ("innen", 5.0))

    # Rueckwand: USB-C, microSD, Ein/Aus. Innen auf 3 mm abgesenkt, damit Stecker/Karte bis in die Buchse reichen.
    back.slot([USB[0], D / 2, USB[1]], 24, 16, 2, "Absenkung innen 24x16, 6 tief", ("innen", 6.0))
    back.slot([USB[0], D / 2, USB[1]], 13, 7.5, 3, "USB-C 13x7,5")
    back.slot([SD[0], D / 2, SD[1]], *SD_POCKET, 2, f"Absenkung innen {SD_POCKET[0]:g}x{SD_POCKET[1]:g}, 6 tief".replace(".", ","),
              ("innen", 6.0))
    back.slot([SD[0], D / 2, SD[1]], 13, 2.5, 1, "microSD 13x2,5 (optional)")
    back.hole([SWITCH[0], D / 2, SWITCH[1]], 6.5, "Kippschalter Ø6,5")
    back.hole([SWITCH[0], D / 2, SWITCH[1]], 16.0, "Ansenkung innen Ø16, 6 tief", ("innen", 6.0))

    # Boden: 4 Schrauben in die Eckleisten, 4 Platinenbolzen
    c = XI - POST / 2
    for sx in (-1, 1):
        for sy in (-1, 1):
            bottom.hole([sx * c, sy * c, 0], 4.0, "Schraube 3,5x25 versenkt")
    for bx, by in PCB_HOLES:
        bottom.hole([PX + bx, PY - by, 0], 3.4, "M3 Senkkopf fuer Platinenbolzen")
    return [top, front, back, left, right, bottom]


# ---------------------------------------------------------------- Innenleben
# Primitive: box (Mitte, Groesse), cyl (Fusspunkt, Achse x|y|z, Laenge, kann negativ sein),
# tube (wie cyl mit Innendurchmesser), sphere. "g" = Gruppe, bewegt sich beim Auseinanderziehen mit.
def box(name, g, c, center, size, glow=False):
    return {"kind": "box", "name": name, "g": g, "c": c, "p": center, "s": size, "glow": glow}


def cyl(name, g, c, base, axis, d, h, d_in=None):
    p = list(base)
    if h < 0:
        p["xyz".index(axis)] += h
        h = -h
    k = {"kind": "tube" if d_in else "cyl", "name": name, "g": g, "c": c, "p": p, "axis": axis,
         "d": d, "h": h}
    if d_in:
        k["d_in"] = d_in
    return k


def sphere(name, g, c, center, d):
    return {"kind": "sphere", "name": name, "g": g, "c": c, "p": center, "d": d}


def pcb_xy(bx, by):
    return PX + bx, PY - by


def pcb_box(name, c, bx0, by0, bx1, by1, z0, z1):
    x0, y0 = pcb_xy(bx0, by0)
    x1, y1 = pcb_xy(bx1, by1)
    return box(name, "boden", c, [(x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2],
               [abs(x1 - x0), abs(y1 - y0), z1 - z0])


def build_parts():
    P = []
    zt = PCB_Z + 1.6                 # Oberseite Platine
    # Eckleisten
    for sx in (-1, 1):
        for sy in (-1, 1):
            P.append(box("Eckleiste 12x12", "fest", "#c99a5b",
                         [sx * (XI - POST / 2), sy * (YI - POST / 2), (T + Z_TOP_IN) / 2],
                         [POST, POST, Z_TOP_IN - T]))
    # Traegerplatine mit Modulen
    P.append(pcb_box("Trägerplatine 139,5 x 99,5", "#1f6f4a", PCB_X0, 0, PCB_X1, PCB_H, PCB_Z, zt))
    for bx, by in PCB_HOLES:
        x, y = pcb_xy(bx, by)
        P.append(cyl("Abstandsbolzen M3 x 10", "boden", "#c8a24a", [x, y, T], "z", 5.5, 10))
    s = zt + 8.5                     # Oberkante Buchsenleisten
    # U1 ESP32-S3-DevKitC-1: Reihen 22,86 mm (Espressif-DXF), Board 25,4 mm breit, Antenne an der hinteren Kante
    for bx in (10.0, 32.86):
        P.append(pcb_box("Buchsenleiste 1x22", "#202020", bx - 1.25, 6, bx + 1.25, 62, zt, s))
    P.append(pcb_box("ESP32-S3-DevKitC-1 (U1)", "#2a2a2e", 8.73, -1.0, 34.13, 62.5, s + 2.5, s + 4.1))
    P.append(pcb_box("ESP32-S3-DevKitC-1 (U1)", "#b8bcc2", 12.43, 0.0, 30.43, 18.0, s + 4.1, s + 7.2))
    # U6 ESP32-DevKitC V4 (Bluetooth): gedreht, Antenne ueber der rechten Kante
    for by in (60.0, 85.4):
        P.append(pcb_box("Buchsenleiste 1x19", "#202020", 50, by - 1.25, 98, by + 1.25, zt, s))
    P.append(pcb_box("ESP32-DevKitC V4 (U6, Bluetooth)", "#2a2a2e", 47.0, 58.75, U6_END, 86.65, s + 2.5, s + 4.1))
    P.append(pcb_box("ESP32-DevKitC V4 (U6, Bluetooth)", "#b8bcc2", U6_END - 20, 63.7, U6_END, 81.7, s + 4.1, s + 7.2))
    # kleine Module und Bauteile
    P.append(pcb_box("Pololu S7V8F3 3,3 V (U2)", "#3a6fb5", 43.0, 4.5, 56.6, 19.6, s, s + 1.6))
    P.append(pcb_box("Pololu U1V11F5 5 V (U3)", "#3a6fb5", 58.0, 4.5, 71.6, 19.6, s, s + 1.6))
    P.append(pcb_box("MAX98357A Verstaerker (U4)", "#1d3c8f", 42.0, 30.5, 61.2, 51.6, s, s + 1.6))
    P.append(pcb_box("74AHCT125 (U5)", "#151515", 70.5, 25.0, 89.5, 32.0, zt, zt + 4.5))
    P.append(pcb_box("Wannenstecker RFID (J3)", "#151515", 34.5, 84.0, 43.5, 103.0, zt, zt + 9))
    for bx, label in ((11.0, "JST-XH Tasten (J6)"), (25.0, "JST-XH Drehgeber (J7)"), (62.0, "JST-XH SD (J4)")):
        P.append(pcb_box(label, "#f2efe6", bx - 6, 90.5, bx + 6, 96.5, zt, zt + 7))
    # Modulplaetze links: aufgeklebt auf Schaumklebeband (ca. 1 mm), Koerper wie in gen_netlist.PAD_MODULES
    P.append(pcb_box("Schutzplatine 1S LiFePO4 (U8)", "#2453a6", -34.7, 11.27, -4.7, 21.27, zt + 1, zt + 2.6))
    P.append(pcb_box("TP5000 Lademodul 3,6 V (U7)", "#2453a6", -34.7, 25.77, -8.7, 43.77, zt + 1, zt + 2.6))
    P.append(pcb_box("TP5000 Lademodul 3,6 V (U7)", "#151515", -24.7, 31.8, -18.7, 37.8, zt + 2.6, zt + 3.6))
    P.append(pcb_box("DAC PCM5102A (U9)", "#5b2a86", -34.7, 50.35, -1.7, 74.35, zt + 1, zt + 2.6))
    P.append(pcb_box("JST-XH Klinke (J8)", "#f2efe6", -37.5, 85.0, -25.0, 91.0, zt, zt + 7))
    for bx, label in ((-28.0, "JST-XH Akku (J1)"), (-17.0, "JST-XH USB 5 V (J9)")):
        P.append(pcb_box(label, "#f2efe6", bx - 2.5, 1.0, bx + 5.0, 7.0, zt, zt + 7))
    x, y = pcb_xy(65.0, 48.0)
    P.append(cyl("Elko 470 µF (C1)", "boden", "#1c3f7a", [x, y, zt], "z", 8, 12))

    # Akku, Laden, Schutz
    # Akkuhalter 4 mm weiter vorne (y -74 ... -44): 4,5 mm Luft zur Vorderkante der Platine (y = -39,5)
    P.append(box("Akkuhalter 26650", "boden", "#1a1a1a", [-10, -59, T + 11], [80, 30, 22]))
    P.append(cyl("LiFePO4-Zelle 26650", "boden", "#2f8f9d", [-42.5, -59, T + 15], "x", 26, 65))
    # USB-C- und microSD-Breakout waagrecht auf je einer Konsole, Buchse vorne am Grund der Tasche
    yb = D / 2 - 3.0                 # Grund der Taschen (Restwand 3)
    for top, name, col, size, sock in ((USB_BOARD_TOP, "USB-C-Buchse (Breakout)", "#2453a6", (14, 15), (9, 7.4, 3.2)),
                                       (SD_BOARD_TOP, "microSD-Breakout", "#1f3f7a", (25.4, 22.9), (14, 14, 1.8))):
        zk = top - 1.6               # Oberkante Konsole = Unterseite Breakout
        P.append(box("Konsole (Breakout)", "rueck", "#d8b07a", [USB[0], YI - KONSOLE[1] / 2, zk - T / 2],
                     [KONSOLE[0], KONSOLE[1], T]))
        P.append(box(name, "rueck", col, [USB[0], yb - size[1] / 2, top - 0.8], [size[0], size[1], 1.6]))
        P.append(box(name, "rueck", "#c9ccd0", [USB[0], yb - sock[1] / 2, top + sock[2] / 2], list(sock)))
    P.append(cyl("Kippschalter Ein/Aus", "rueck", "#9aa0a6", [SWITCH[0], YI + 3, SWITCH[1]], "y", 13, -18))
    P.append(cyl("Kippschalter Ein/Aus", "rueck", "#c9ccd0", [SWITCH[0], D / 2, SWITCH[1]], "y", 3, 12))
    for fx, fy in FEET:
        P.append(cyl("Gummifuss Ø15", "boden", "#2b2b2b", [fx, fy, 0], "z", 15, -4))

    # Front: Lautsprecher und LED-Ring
    yf = -YI                         # Innenseite Front
    # Kopfhoererbuchse (Mutter aussen), Kabel zu J8 auf der Platine
    P.append(cyl("Klinkenbuchse 3,5 mm (J8)", "front", "#c9ccd0", [JACK[0], -D / 2, JACK[1]], "y", 9, -2.5))
    P.append(cyl("Klinkenbuchse 3,5 mm (J8)", "front", "#2b2b2b", [JACK[0], yf - 4.0, JACK[1]], "y", 11, 16))
    yp = yf - SPK_POCKET[1]          # Grund der Lautsprechertasche
    P.append(cyl("Lautsprecher 50 mm", "front", "#3b3b3b", [0, yp, SPK_Z], "y", SPK_FRAME, 3))
    P.append(cyl("Lautsprecher 50 mm", "front", "#555555", [0, yp, SPK_Z], "y", 40, 1.2))
    P.append(cyl("Lautsprecher 50 mm", "front", "#2a2a2a", [0, yp + 3, SPK_Z], "y", 32, 25))
    P.append(cyl("LED-Ring 24 x WS2812", "front", "#1d1d1d", [0, yp + 1.6, SPK_Z], "y", RING_OD, 1.6, RING_ID))
    for i in range(24):
        a = math.radians(i * 15 + 7.5)
        P.append(box("LED-Ring 24 x WS2812", "front", "#ffd9a0",
                     [RING_LED_R * math.cos(a), yp + 0.8, SPK_Z + RING_LED_R * math.sin(a)], [5, 1.6, 5],
                     glow=True))
    P.append(cyl("Moosgummi-Ring", "front", "#333333", [0, yp + 3.2, SPK_Z], "y", FOAM[0], yf - yp - 3.2, FOAM[1]))
    # Halteplatte liegt aussen auf der Innenflaeche der Front auf (Rahmen um das Mittelloch in Stuecken, Fase unten als Stufe)
    a, b = HP / 2, HP_HOLE / 2
    for cx, cz, sx, sz in ((0, a - (a - b) / 2, HP, a - b), (0, -(a + b + HP_FASE) / 2 + HP_FASE, HP, a - b - HP_FASE),
                           (a - (a - b) / 2, 0, a - b, 2 * b), (-(a - (a - b) / 2), 0, a - b, 2 * b)):
        P.append(box("Halteplatte Lautsprecher", "front", "#d8b07a", [cx, yf + T / 2, SPK_Z + cz], [sx, T, sz]))
    P.append(box("Halteplatte Lautsprecher", "front", "#d8b07a", [0, yf + (T - HP_FASE) / 2, SPK_Z - a + HP_FASE / 2],
                 [HP, T - HP_FASE, HP_FASE]))

    # Deckel: Taster, Drehgeber, RFID-Leser
    colors = {"Zurück": "#f2b705", "Play": "#2e9e5b", "Vor": "#2f7fd6"}
    for dx, name in ((-BTN_DX, "Zurück"), (0.0, "Play"), (BTN_DX, "Vor")):
        P.append(cyl(f"Arcade-Taster 24 mm ({name})", "deckel", colors[name], [dx, BTN_Y, H], "z", 22, 6))
        P.append(cyl(f"Arcade-Taster 24 mm ({name})", "deckel", "#e9e9e9", [dx, BTN_Y, H], "z", 30, 2.5))
        P.append(cyl(f"Arcade-Taster 24 mm ({name})", "deckel", "#d9d9d9", [dx, BTN_Y, Z_TOP_IN], "z", 24, -22))
        P.append(cyl(f"Arcade-Taster 24 mm ({name})", "deckel", "#d9d9d9", [dx, BTN_Y, Z_TOP_IN], "z", 30, -4))
    P.append(cyl("Drehknopf Ø30", "deckel", "#3d2b1f", [KNOB[0], KNOB[1], H], "z", 30, 16))
    P.append(box("Drehgeber EC11", "deckel", "#9aa0a6", [KNOB[0], KNOB[1], Z_TOP_IN - 3.5], [12, 13, 7]))
    P.append(box("RFID-Leser PN5180", "deckel", "#1f4fa3",
                 [SPOT[0], SPOT[1], Z_TOP_IN - 11 - 0.8], [PN5180[0], PN5180[1], 1.6]))
    for sx in (-1, 1):
        for sy in (-1, 1):
            P.append(cyl("Abstandshalter PN5180", "deckel", "#c8a24a",
                         [SPOT[0] + sx * (PN5180[0] / 2 - 4), SPOT[1] + sy * (PN5180[1] / 2 - 4), Z_TOP_IN],
                         "z", 5, -11))
    # Beispielfigur auf dem Figurenplatz
    zb = H - SPOT_DEPTH
    P.append(cyl("Beispielfigur", "figur", "#e26d5a", [SPOT[0], SPOT[1], zb], "z", 45, 6))
    P.append(cyl("Beispielfigur", "figur", "#f0a04b", [SPOT[0], SPOT[1], zb + 6], "z", 30, 34))
    P.append(sphere("Beispielfigur", "figur", "#f5d0a9", [SPOT[0], SPOT[1], zb + 52], 32))
    return P


# ---------------------------------------------------------------- Zuschnitt
def cutlist(panels):
    rows = [["Teil", "Anzahl", "Laenge mm", "Breite mm", "Dicke mm", "Material", "Hinweis"]]
    for p in panels:
        rows.append([p.name, 1, f"{max(p.w, p.h):g}", f"{min(p.w, p.h):g}", f"{T:g}",
                     "Birke-Multiplex", p.note])
    rows.append(["Eckleiste", 4, f"{Z_TOP_IN - T:g}", f"{POST:g}", f"{POST:g}", "Buche Vierkant",
                 "Fase 1 x 45 an der Eckkante; mit eingelegtem Boden als Anschlag in die Ecken leimen"])
    return rows


# ---------------------------------------------------------------- OpenSCAD
def f(x):
    return f"{x:.3f}".rstrip("0").rstrip(".")


def scad_2d(ft):
    if ft["type"] == "circle":
        return f"translate([{f(ft['u'])},{f(ft['v'])}]) circle(d={f(ft['d'])});"
    w, h, r = ft["w"], ft["h"], ft["r"]
    return (f"translate([{f(ft['u'] - w / 2 + r)},{f(ft['v'] - h / 2 + r)}]) "
            f"offset(r={f(r)}) square([{f(w - 2 * r)},{f(h - 2 * r)}]);")


def scad_pocket(ft):
    d = ft["depth"]
    if ft["type"] == "falz":
        x0 = ft["u"] - ft["w"] / 2 - (0.01 if ft["edge"] == "links" else 0)
        return (f"translate([{f(x0)},-0.01,{f(-T - 0.01)}]) "
                f"cube([{f(ft['w'] + 0.01)},{f(ft['h'] + 0.02)},{f(d + 0.01)}]);")
    z0 = -d if ft["pocket"] == "aussen" else -T - 0.01
    return f"translate([0,0,{f(z0)}]) linear_extrude({f(d + 0.01)}) {scad_2d(ft)}"


def scad(panels, parts):
    out = ["// Musikbox-Holzgehaeuse, erzeugt von gen_gehaeuse.py - nicht von Hand aendern.",
           "// explode: Platten auseinanderziehen (0 = zusammengebaut). innenleben: Bauteile zeigen.",
           "explode = 0;      // [0:5:80]", "innenleben = true;", "figur = true;", "$fn = 48;", ""]
    dirs = {p.key: p.N for p in panels}
    dirs.update({"fest": [0, 0, 0], "figur": [0, 0, 1]})
    for p in panels:
        through = [scad_2d(x) for x in p.features if "pocket" not in x]
        pockets = [scad_pocket(x) for x in p.features if "pocket" in x]
        U, V, N, o = p.U, p.V, p.N, p.origin
        m = (f"[[{U[0]},{V[0]},{N[0]},{f(o[0])}],[{U[1]},{V[1]},{N[1]},{f(o[1])}],"
             f"[{U[2]},{V[2]},{N[2]},{f(o[2])}],[0,0,0,1]]")
        out.append(f"// {p.name} {f(p.w)} x {f(p.h)} x {f(T)}")
        out.append(f"translate(explode*[{N[0]},{N[1]},{N[2]}]) color(\"BurlyWood\") multmatrix({m}) difference() {{")
        out.append(f"  translate([0,0,{f(-T)}]) linear_extrude({f(T)}) difference() {{")
        out.append(f"    square([{f(p.w)},{f(p.h)}]);")
        out += ["    " + t for t in through]
        out.append("  }")
        out += ["  " + t for t in pockets]
        out.append("}")
    out.append("")
    out.append("if (innenleben) {")
    for k in parts:
        dvec = dirs.get(k["g"], [0, 0, 0])
        guard = "figur && " if k["g"] == "figur" else ""
        mv = f"translate(explode*[{dvec[0]},{dvec[1]},{dvec[2]}]) color(\"{k['c']}\")"
        p = k["p"]
        if k["kind"] == "box":
            s = k["s"]
            body = (f"translate([{f(p[0] - s[0] / 2)},{f(p[1] - s[1] / 2)},{f(p[2] - s[2] / 2)}]) "
                    f"cube([{f(s[0])},{f(s[1])},{f(s[2])}]);")
        elif k["kind"] == "sphere":
            body = f"translate([{f(p[0])},{f(p[1])},{f(p[2])}]) sphere(d={f(k['d'])});"
        else:
            rot = {"x": "rotate([0,90,0]) ", "y": "rotate([-90,0,0]) ", "z": ""}[k["axis"]]
            if k["kind"] == "tube":
                shape = (f"difference() {{ cylinder(d={f(k['d'])},h={f(k['h'])}); "
                         f"translate([0,0,-0.1]) cylinder(d={f(k['d_in'])},h={f(k['h'] + 0.2)}); }}")
            else:
                shape = f"cylinder(d={f(k['d'])},h={f(k['h'])});"
            body = f"translate([{f(p[0])},{f(p[1])},{f(p[2])}]) {rot}{shape}"
        cond = f"if (figur) " if guard else ""
        out.append(f"  {cond}{mv} {body}  // {k['name']}")
    out.append("}")
    return "\n".join(out) + "\n"


# ---------------------------------------------------------------- Bohrschablonen
def svg_template(p):
    m = 12.0                                   # Rand fuer Beschriftung
    W2, H2 = p.w + 2 * m, p.h + 2 * m + 22
    def X(u): return m + u
    def Y(v): return m + 14 + (p.h - v)
    s = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{f(W2)}mm" height="{f(H2)}mm" '
         f'viewBox="0 0 {f(W2)} {f(H2)}" font-family="Arial, sans-serif">',
         '<rect width="100%" height="100%" fill="#fff"/>',
         f'<text x="{m}" y="7" font-size="4.2" font-weight="bold">Musikbox – {p.name} '
         f'{f(p.w)} x {f(p.h)} mm, Ansicht von AUSSEN</text>',
         f'<text x="{m}" y="12" font-size="2.8">In Originalgroesse drucken (100 %, nicht anpassen). '
         f'Kontrollmass: Balken unten = 50 mm.</text>',
         f'<rect x="{X(0)}" y="{Y(p.h)}" width="{f(p.w)}" height="{f(p.h)}" fill="none" stroke="#000" stroke-width="0.35"/>']
    seen = set()
    for ft in p.features:
        cx, cy = X(ft["u"]), Y(ft["v"])
        pocket = "pocket" in ft
        style = ('fill="none" stroke="#c0392b" stroke-width="0.3" stroke-dasharray="1.2 0.8"' if pocket
                 else 'fill="none" stroke="#000" stroke-width="0.25"')
        if ft["type"] == "falz":
            s.append(f'<rect x="{f(cx - ft["w"] / 2)}" y="{f(cy - ft["h"] / 2)}" width="{f(ft["w"])}" '
                     f'height="{f(ft["h"])}" {style}/>')
            continue
        if ft["type"] == "circle":
            s.append(f'<circle cx="{f(cx)}" cy="{f(cy)}" r="{f(ft["d"] / 2)}" {style}/>')
        else:
            s.append(f'<rect x="{f(cx - ft["w"] / 2)}" y="{f(cy - ft["h"] / 2)}" width="{f(ft["w"])}" '
                     f'height="{f(ft["h"])}" rx="{f(ft["r"])}" {style}/>')
        if not pocket:
            k = min(2.0, ft.get("d", 4) / 2 + 1)
            s.append(f'<path d="M{f(cx - k)} {f(cy)}H{f(cx + k)}M{f(cx)} {f(cy - k)}V{f(cy + k)}" '
                     f'stroke="#000" stroke-width="0.15"/>')
        if ft["label"] not in seen and not ft["label"].startswith(("Gitter", "LED")):
            seen.add(ft["label"])
            hw = ft.get("d", ft.get("w", 6)) / 2
            hh = ft.get("d", ft.get("h", 6)) / 2
            if pocket:   # unter die Form, damit sie nicht mit dem Durchbruch kollidiert
                s.append(f'<text x="{f(cx - hw)}" y="{f(cy + hh + 3.5)}" font-size="2.4" '
                         f'fill="#c0392b">{ft["label"]}</text>')
            elif hw >= 10:  # grosse Loecher: darunter, sonst laeuft der Text in das naechste Loch
                s.append(f'<text x="{f(cx - hw)}" y="{f(cy + hh + 4)}" font-size="2.6">{ft["label"]} '
                         f'<tspan x="{f(cx - hw)}" dy="3.2" fill="#555">(x {f(ft["u"])} / y {f(ft["v"])})</tspan></text>')
            else:        # rechts daneben, mit Mittelpunkt ab linker unterer Ecke
                s.append(f'<text x="{f(cx + hw + 1.5)}" y="{f(cy + 1)}" font-size="2.6">{ft["label"]} '
                         f'<tspan fill="#555">(x {f(ft["u"])} / y {f(ft["v"])})</tspan></text>')
    if p.key == "front":
        s.append(f'<text x="{f(X(p.w / 2 + 34))}" y="{f(Y(SPK_Z + 20))}" font-size="2.6">'
                 f'Gitter: Ø4 im 6,5-mm-Raster; LED: 24 x Ø5 auf Kreis Ø59</text>')
    yb = H2 - 5
    s.append(f'<path d="M{m} {f(yb)}h50" stroke="#000" stroke-width="0.5"/>'
             f'<text x="{m + 52}" y="{f(yb + 1)}" font-size="2.8">50 mm</text>')
    s.append(f'<text x="{f(m + 75)}" y="{f(yb + 1)}" font-size="2.6" fill="#c0392b">'
             f'gestrichelt rot = Tasche/Absenkung, nicht durchbohren</text>')
    s.append("</svg>")
    return "\n".join(s) + "\n"


# ---------------------------------------------------------------- Ausgabe
def main():
    panels = build_panels()
    parts = build_parts()

    rows = cutlist(panels)
    with open(os.path.join(HERE, "zuschnitt.csv"), "w", newline="", encoding="utf-8") as fh:
        csv.writer(fh, delimiter=";").writerows(rows)

    with open(os.path.join(HERE, "musikbox-gehaeuse.scad"), "w", encoding="utf-8", newline="\n") as fh:
        fh.write(scad(panels, parts))

    tdir = os.path.join(HERE, "schablonen")
    os.makedirs(tdir, exist_ok=True)
    for p in panels:
        if p.features:
            with open(os.path.join(tdir, f"{p.key}.svg"), "w", encoding="utf-8", newline="\n") as fh:
                fh.write(svg_template(p))

    data = {"dims": {"W": W, "D": D, "H": H, "T": T},
            "panels": [p.data() for p in panels], "parts": parts, "cutlist": rows}
    with open(os.path.join(HERE, "viewer_template.html"), encoding="utf-8") as fh:
        html = fh.read()
    html = html.replace("/*__DATA__*/null", json.dumps(data, ensure_ascii=False, separators=(",", ":")))
    with open(os.path.join(HERE, "musikbox-gehaeuse.html"), "w", encoding="utf-8", newline="\n") as fh:
        fh.write(html)

    holes = sum(1 for p in panels for x in p.features if "pocket" not in x)
    print(f"Gehaeuse {W:g} x {D:g} x {H:g} mm, {len(panels)} Platten, {holes} Bohrungen, {len(parts)} Bauteile")


if __name__ == "__main__":
    main()

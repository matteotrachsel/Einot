#!/usr/bin/env python3
"""Baut die Platine musikbox-traeger.kicad_pcb mit dem Python von KiCad (Modul pcbnew).

Aufruf unter Windows (KiCad 9):
  "C:\\Program Files\\KiCad\\9.0\\bin\\python.exe" hardware\\tools\\build_pcb.py

Schritte:
  place    Footprints aus den KiCad-Bibliotheken laden, platzieren, Netze zuweisen,
           Umriss, Bohrungen, Sperrflaeche unter der Antenne, Beschriftung -> .kicad_pcb
  dsn      Specctra-DSN fuer den Autorouter (Freerouting) exportieren
  ses      geroutete Leiterbahnen (.ses) importieren, GND-Flaechen fuellen, speichern
  stitch   nur die GND-Stitching-Vias neu setzen
  silk     nur Bestueckungsdruck nachbessern (Linien kuerzen, Texte von Vias wegschieben)
Ohne Argument: nur "place".

Koordinaten in mm, Ursprung = Ecke oben links des urspruenglichen 99,5-mm-Bereichs. Die Platine ist nach links
bis x = X0 erweitert (Modulplaetze fuer Lader, Schutzplatine und DAC): 139,5 x 99,5 mm.
"""
import os
import sys

import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gen_netlist as G  # noqa: E402
import gen_kicad as K  # noqa: E402

KICAD_DIR = os.path.join(os.path.dirname(HERE), "kicad")
PCB = os.path.join(KICAD_DIR, "musikbox-traeger.kicad_pcb")
DSN = os.path.join(KICAD_DIR, "musikbox-traeger.dsn")
SES = os.path.join(KICAD_DIR, "musikbox-traeger.ses")
OX, OY = 50.0, 50.0          # Lage der Platinenecke auf dem Blatt
W, H, R_CORNER = 99.5, 99.5, 2.0     # rechter Rand / Hoehe
X0 = -40.0                    # linker Rand: Platz fuer Lader U7, Schutzplatine U8 und DAC U9 (139,5 mm breit:
                              # Antenne von U6 bleibt im Gehaeuse, Platine passt zwischen die Eckleisten)
SILK_W = 0.2                  # JLCPCB-DFM warnt unter 0,2 mm Strichstaerke
SILK_PAD_CLEAR = 0.2          # Bestueckungsdruck -> Pad-Kupfer (JLCPCB-DFM)
SILK_VIA_CLEAR = 0.15         # Bestueckungsdruck -> Via-Kupfer, also >= 0,35 mm zur Bohrung

# Ref: (x, y, Drehung in Grad gegen den Uhrzeigersinn)
PLACE = {
    # ESP32-S3-DevKitC-1: J1 bei x=10, J3 bei x=32,86 (Reihen 22,86 mm, Espressif-DXF); Antenne ragt oben ueber den Rand
    "U1": (10.0, 2.0, 0),
    # Unter dem DevKit, Spalte A (Signale von J1): 3,3-V-Entkopplung nahe Pin 1/2, Pull-ups und Entprellung
    "C6": (13.5, 6.0, 0),
    "R11": (20.62, 17.0, 180), "C11": (13.0, 20.0, 0),
    "R12": (20.62, 23.0, 180), "C12": (13.0, 26.0, 0),
    "R9": (20.62, 29.0, 180), "C9": (13.0, 32.0, 0),
    "R10": (20.62, 35.0, 180), "C10": (13.0, 38.0, 0),
    "R8": (20.62, 44.0, 180), "C8": (13.0, 47.0, 0),
    # Spalte B (Signale von J3): Akku-Teiler, Pull-ups SD, 5-V-Freigabe. Stehende Widerstaende: zwischen den
    # Reihen (22,86 mm) passen nicht zwei liegende Spalten
    "R1": (24.2, 6.0, 0), "R2": (24.2, 9.5, 0), "C7": (24.6, 13.0, 0),
    "R3": (24.2, 18.0, 0), "R6": (24.2, 21.5, 0),
    "R7": (24.2, 25.0, 0), "R5": (24.2, 28.5, 0),
    # Rechts neben J3: Serienwiderstaende zum Bluetooth-Modul (1 kOhm) und zum Verstaerker-SD (2,2 kOhm)
    "R22": (37.0, 22.0, 0), "R20": (37.0, 53.5, 0), "R21": (37.0, 57.0, 0), "R18": (40.5, 41.0, 90),
    "C16": (36.5, 29.0, 0),
    # 33 Ohm in den I2S-Leitungen, stehend links neben J1 (GPIO4/5/6)
    "R15": (3.0, 6.0, 0), "R16": (3.0, 9.1, 0), "R17": (3.0, 12.2, 0),
    # Stromversorgung oben rechts (Kondensatoren direkt an den Wandler-Pins, frei vor U4-Lautsprecherklemme)
    "U2": (46.0, 18.0, 90), "U3": (61.0, 18.0, 90),
    "C5": (44.5, 25.0, 0), "C2": (58.5, 25.0, 180), "C3": (68.6, 25.5, 180),
    "TP1": (85.0, 20.0, 0), "TP2": (88.7, 20.0, 0), "TP3": (92.4, 20.0, 0), "TP4": (96.1, 20.0, 0),
    # Verstaerker (Modul 19,1 x 17,8 mm ragt nach oben bis y = 33,5; Klemme oben hat freien Drahtzugang)
    "U4": (44.0, 50.0, 90), "C1": (65.0, 48.0, 0), "JP2": (50.0, 55.0, 90),
    # LED-Pegelwandler (C4 direkt an U5 Pin 14, R4 direkt zwischen U5 Pin 3 und J5 Pin 2)
    "U5": (74.0, 28.0, 0), "C4": (81.62, 23.5, 180), "R4": (86.5, 30.0, 270),
    # Stecker rechter Rand (Pins nach unten)
    "J5": (96.0, 30.0, 270),
    # Bluetooth-Modul ESP32-DevKitC V4 quer unten rechts: Pin 1 rechts, Antenne ragt ueber den rechten Rand,
    # USB zeigt nach links (frei zugaenglich zum Flashen). Leisten bei y = 60 und y = 85,4.
    "U6": (97.3, 60.0, 270), "C13": (53.5, 64.0, 0), "JP3": (49.0, 64.0, 0),
    # Linke Erweiterung: Akku (J1) -> Schutzplatine U8 -> Schalter J2; USB-5V (J9) -> Lader U7; DAC U9 -> 220 Ohm
    # (R13/R14) -> Klinke J8. Module kleben im Umriss, Draehte zu den Pads.
    "J1": (-28.0, 4.0, 0), "J9": (-17.0, 4.0, 0), "J2": (-9.0, 4.0, 0),
    "U8": (-37.0, 15.0, 0), "U7": (-37.0, 33.5, 0), "C14": (-36.0, 47.0, 0), "U9": (-37.0, 56.0, 0),
    "R13": (-12.0, 77.5, 180), "R14": (-12.0, 81.5, 180), "J8": (-35.0, 88.0, 0), "R19": (-12.0, 88.0, 0),
    # Debug: Logikanalysator-Leiste links neben U1, ESP-Prog-Stecker oben rechts
    "J12": (5.0, 22.0, 0), "J10": (76.0, 6.0, 0), "J11": (86.5, 6.0, 0),
    # Stecker unterer Rand (C15 direkt am SD-Stecker J4 fuer 40-MHz-SDIO-Spitzenstroeme)
    "J6": (11.0, 94.0, 0), "J7": (25.0, 94.0, 0), "J3": (39.0, 93.5, 90), "JP1": (40.0, 84.0, 90),
    "C15": (57.0, 91.5, 270), "J4": (62.0, 94.0, 0), "C17": (77.0, 93.0, 0), "C18": (27.5, 85.0, 0),
    # Befestigung
    "H1": (X0 + 4.0, 4.0, 0), "H2": (96.0, 4.0, 0), "H3": (X0 + 4.0, 95.5, 0), "H4": (96.0, 95.5, 0),
}

# Platz fuer aufgesteckte Module (echte Platinenmasse, Bauteile zeigen nach oben): Ref -> (x0, y0, x1, y1, Text)
MODULE_OUTLINES = {
    "U2": (44.1, 2.8, 55.5, 19.8, "U2 S7V8F3"),
    "U3": (59.1, 4.0, 70.5, 19.8, "U3 U1V11F5"),
    "U4": (42.1, 33.5, 61.2, 52.0, "U4 MAX98357A"),
}

# Alle Schrifthoehen >= 1,0 mm (JLCPCB-Empfehlung fuer sauberen Druck bei 0,2 mm Strichstaerke)
LABELS = [  # (Text, x, y, Groesse[, Drehung])  Steckerbeschriftung enthaelt die Referenz
    ("J1 AKKU + -", -27.5, 9.2, 1.0),
    ("J9 USB 5V G", -16.0, 9.2, 1.0),
    ("J2 EIN", -8.5, 9.8, 1.0),
    ("J3 RFID", 47.0, 85.8, 1.0),
    ("J4 SD 3V3 G CLK CMD D0", 69.5, 89.2, 1.0),
    ("J5 LED 5V DIN G", 90.5, 32.5, 1.0, 90),
    ("J6 PLY NXT PRV G", 14.75, 89.2, 1.0),
    ("J7 A C B", 27.5, 89.2, 1.0),
    ("J8 KLINKE L R G DET", -30.0, 83.6, 1.0),
    ("JP3 BT-5V", 49.0, 69.6, 1.0),
    # ESP-Prog-Stecker: Pin 1 = quadratisches Pad, Belegung auf der Rueckseite
    ("J10 PROG S3", 77.27, 13.8, 1.0), ("J11 PROG BT", 87.77, 15.4, 1.0),
    ("J12", 5.0, 19.6, 1.0), ("BCK", 1.9, 22.0, 1.0), ("LRC", 1.9, 24.54, 1.0), ("DAT", 1.9, 27.08, 1.0),
    ("BTX", 1.9, 29.62, 1.0), ("BRX", 1.9, 32.16, 1.0), ("DET", 1.9, 34.7, 1.0), ("AMP", 1.9, 37.24, 1.0),
    ("G", 1.9, 39.78, 1.0),
    ("JP1 3V3 RFID", 41.3, 80.8, 1.0),
    ("U6 BLUETOOTH", 74.0, 68.0, 1.0),
    ("JP2 12dB", 51.3, 57.3, 1.0),
    ("U1 ESP32-S3-DevKitC-1", 21.43, 61.0, 1.0),
    ("SHDN VIN G 3V3", 49.8, 21.0, 1.0),
    ("SHDN VIN G 5V", 64.8, 21.0, 1.0),
    ("LRC BCK DIN GAIN SD G VIN", 51.6, 31.6, 1.0),
    ("VSYS 3V3 5V GND", 90.55, 23.2, 1.0),
    ("ANTENNE: kein Kupfer", 21.4, 1.5, 1.0),
    ("ANTENNE", 97.4, 72.7, 1.0, 90),
]
# Rueckseite (gespiegelt), inkl. Platzhalter fuer die JLCPCB-Fertigungsnummer (kostenlos an fester Stelle)
LABELS_BACK = [
    ("Musikbox Traeger v1.3", 75.0, 71.5, 1.5),
    ("github.com/matteotrachsel/Einot", 75.0, 74.2, 1.0),
    ("JLCJLCJLCJLC", 75.0, 77.0, 1.0),
    ("J10/J11 ESP-Prog: 1 EN  2 3V3  3 TX  4 G  5 RX  6 IO0", 70.0, 80.0, 1.0),
]


def mm(v):
    return pcbnew.FromMM(v)


def pt(x, y):
    return pcbnew.VECTOR2I(mm(OX + x), mm(OY + y))


def footprint_dirs():
    dirs = []
    for key in ("KICAD10_FOOTPRINT_DIR", "KICAD9_FOOTPRINT_DIR", "KICAD8_FOOTPRINT_DIR"):
        if os.environ.get(key):
            dirs.append(os.environ[key])
    exe = os.path.dirname(sys.executable)
    dirs.append(os.path.normpath(os.path.join(exe, "..", "share", "kicad", "footprints")))
    return [d for d in dirs if os.path.isdir(d)]


def load_fp(fpid):
    lib, name = fpid.split(":")
    if lib == "Musikbox":
        path = os.path.join(KICAD_DIR, "Musikbox.pretty")
    else:
        for d in footprint_dirs():
            path = os.path.join(d, lib + ".pretty")
            if os.path.isdir(path):
                break
        else:
            raise SystemExit(f"Bibliothek {lib} nicht gefunden in {footprint_dirs()}")
    fp = pcbnew.FootprintLoad(path, name)
    if fp is None:
        raise SystemExit(f"Footprint {fpid} nicht gefunden")
    fp.SetFPID(pcbnew.LIB_ID(lib, name))
    return fp


def add_segment(board, layer, a, b, width=SILK_W):
    s = pcbnew.PCB_SHAPE(board)
    s.SetShape(pcbnew.SHAPE_T_SEGMENT)
    s.SetStart(pt(*a))
    s.SetEnd(pt(*b))
    s.SetLayer(layer)
    s.SetWidth(mm(width))
    board.Add(s)


def add_arc(board, layer, center, start, angle_deg, width):
    s = pcbnew.PCB_SHAPE(board)
    s.SetShape(pcbnew.SHAPE_T_ARC)
    s.SetCenter(pt(*center))
    s.SetStart(pt(*start))
    s.SetArcAngleAndEnd(pcbnew.EDA_ANGLE(angle_deg, pcbnew.DEGREES_T), True)
    s.SetLayer(layer)
    s.SetWidth(mm(width))
    board.Add(s)


def add_text(board, text, x, y, size, rot=0, layer=pcbnew.F_SilkS):
    t = pcbnew.PCB_TEXT(board)
    t.SetText(text)
    t.SetPosition(pt(x, y))
    t.SetLayer(layer)
    if layer == pcbnew.B_SilkS:
        t.SetMirrored(True)
    if rot:
        t.SetTextAngle(pcbnew.EDA_ANGLE(rot, pcbnew.DEGREES_T))
    t.SetTextSize(pcbnew.VECTOR2I(mm(size), mm(size)))
    t.SetTextThickness(mm(max(SILK_W, size * 0.15)))
    board.Add(t)


def outline(board):
    r, e = R_CORNER, pcbnew.Edge_Cuts
    add_segment(board, e, (X0 + r, 0), (W - r, 0), 0.1)
    add_segment(board, e, (W, r), (W, H - r), 0.1)
    add_segment(board, e, (W - r, H), (X0 + r, H), 0.1)
    add_segment(board, e, (X0, H - r), (X0, r), 0.1)
    add_arc(board, e, (X0 + r, r), (X0, r), 90, 0.1)
    add_arc(board, e, (W - r, r), (W - r, 0), 90, 0.1)
    add_arc(board, e, (W - r, H - r), (W, H - r), 90, 0.1)
    add_arc(board, e, (X0 + r, H - r), (X0 + r, H), 90, 0.1)


def zone_points(zone, pts):
    poly = zone.Outline()
    poly.NewOutline()
    for x, y in pts:
        poly.Append(mm(OX + x), mm(OY + y))


def rounded_rect(m, r, steps=6):
    """Rechteck mit Abstand m zum Rand, Ecken mit Radius r - m (folgt dem Platinenumriss)."""
    import math
    rr = r - m
    pts = []
    for cx, cy, a0 in ((W - r, r, 270), (W - r, H - r, 0), (X0 + r, H - r, 90), (X0 + r, r, 180)):
        for i in range(steps + 1):
            a = math.radians(a0 + 90 * i / steps)
            pts.append((cx + rr * math.cos(a), cy + rr * math.sin(a)))
    return pts


def add_gnd_zones(board, gnd):
    rect = rounded_rect(0.5, R_CORNER)
    for layer, prio in ((pcbnew.B_Cu, 0), (pcbnew.F_Cu, 1)):
        z = pcbnew.ZONE(board)
        z.SetLayer(layer)
        z.SetNet(gnd)
        z.SetAssignedPriority(prio)
        try:
            z.SetLocalClearance(mm(0.3))
        except TypeError:
            pass  # neuere API erwartet optional<int>; Projektregel 0,25 mm greift
        z.SetMinThickness(mm(0.3))   # 0,25 liess bei U1 Engstellen < 0,2 mm stehen (DRC connection_width)
        z.SetThermalReliefGap(mm(0.5))
        z.SetThermalReliefSpokeWidth(mm(0.5))
        z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
        z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
        zone_points(z, rect)
        board.Add(z)


# Antenne des WROOM-1 (18 mm breit, mittig auf dem DevKit bei x = 21,43): die Modul-Oberkante liegt
# 6,5 mm ueber Pin 1, also bei y = -4,5. Die Antenne ragt damit ueber den Platinenrand, ihr unteres
# Ende (~6 mm Antennenlaenge -> y ~ 1,5) liegt aber noch ueber der Platine. Sperrflaeche mit Reserve
# bis y = 3, seitlich zwischen den Buchsenleisten (deren Pads bleiben ausserhalb).
# U6 (ESP32-DevKitC V4, um 270 Grad gedreht): Antenne zeigt nach rechts ueber den Rand. Pin 1 liegt bei x = 97,3,
# das Modul ragt ca. 7 mm darueber hinaus; Sperrflaeche vom Pin-1-Ende bis zum Rand, zwischen den Leisten.
ANTENNA_KEEPOUTS = [(11.0, 0.0, 31.8, 3.0), (95.5, 62.5, 99.5, 82.9)]


def add_keepouts(board):
    for i, rect in enumerate(ANTENNA_KEEPOUTS):
        add_keepout(board, rect, "Antenne" if i == 0 else f"Antenne {i + 1}")
    # Freerouting rundet den Randabstand knapp unter 0,3 mm: 0,5 mm breiter Streifen ohne Bahnen und Vias
    e = 0.5
    for i, rect in enumerate(((X0, 0, W, e), (X0, H - e, W, H), (X0, 0, X0 + e, H), (W - e, 0, W, H))):
        add_keepout(board, rect, f"Rand {i + 1}")


def add_keepout(board, rect, name):
    """Kein Kupfer (Flaechen, Bahnen, Vias) unter dem Teil der Antenne, der ueber der Platine liegt."""
    z = pcbnew.ZONE(board)
    z.SetIsRuleArea(True)
    for setter in ("SetDoNotAllowZoneFills", "SetDoNotAllowCopperPour"):
        if hasattr(z, setter):
            getattr(z, setter)(True)
            break
    z.SetDoNotAllowTracks(True)
    z.SetDoNotAllowVias(True)
    z.SetDoNotAllowPads(False)
    z.SetDoNotAllowFootprints(False)
    ls = pcbnew.LSET()
    ls.AddLayer(pcbnew.F_Cu)
    ls.AddLayer(pcbnew.B_Cu)
    z.SetLayerSet(ls)
    z.SetZoneName(name)
    x0, y0, x1, y1 = rect
    zone_points(z, [(x0, y0), (x1, y0), (x1, y1), (x0, y1)])
    board.Add(z)


VREF_LEFT = {"R15", "R16", "R17", "R18"}   # stehende Widerstaende mit Referenz links statt rechts


def place_reference(fp, ref, x, y, rot):
    """Referenz auf den Bauteilkoerper legen, damit sie weder Pads noch Nachbarn ueberdeckt.
    Stecker, Jumper, Module und Bohrungen sind in LABELS/MODULE_OUTLINES beschriftet."""
    t = fp.Reference()
    t.SetTextSize(pcbnew.VECTOR2I(mm(1.0), mm(1.0)))
    t.SetTextThickness(mm(SILK_W))
    if ref.startswith(("J", "H", "U1", "U2", "U3", "U4", "U6", "U7", "U8", "U9")):
        t.SetVisible(False)
        return
    if "_Vertical" in str(fp.GetFPID().GetLibItemName()) and ref.startswith("R"):
        xs = [pcbnew.ToMM(p.GetPosition().x) - OX for p in fp.Pads()]
        ys = [pcbnew.ToMM(p.GetPosition().y) - OY for p in fp.Pads()]
        x = min(xs) - 3.2 if ref in VREF_LEFT else max(xs) + 2.4
        t.SetPosition(pt(x, sum(ys) / len(ys)))
        t.SetTextAngle(pcbnew.EDA_ANGLE(0, pcbnew.DEGREES_T))
        return
    pads = list(fp.Pads())
    cx = sum(pcbnew.ToMM(p.GetPosition().x) for p in pads) / len(pads) - OX
    cy = sum(pcbnew.ToMM(p.GetPosition().y) for p in pads) / len(pads) - OY
    if ref.startswith("TP"):
        cy -= 2.4                      # ueber dem Messpunkt
    elif str(fp.GetFPID().GetLibItemName()).startswith("CP_Radial"):
        d = float(str(fp.GetFPID().GetLibItemName()).split("_D")[1].split("mm")[0])
        cy += d / 2 + 1.0              # unter dem Kreis (im Kreis liegt die Polaritaetsschraffur)
    t.SetPosition(pt(cx, cy))
    t.SetTextAngle(pcbnew.EDA_ANGLE(90 if (ref == "U5" or rot in (90, 270)) else 0, pcbnew.DEGREES_T))


def widen_silk(fp):
    """Bibliotheks-Footprints zeichnen den Bestueckungsdruck mit 0,12 mm; JLCPCB-DFM will >= 0,2 mm."""
    silk = (pcbnew.F_SilkS, pcbnew.B_SilkS)
    w = mm(SILK_W)
    for item in fp.GraphicalItems():
        if item.GetLayer() not in silk:
            continue
        if isinstance(item, pcbnew.PCB_TEXT):
            if item.GetTextThickness() < w:
                item.SetTextThickness(w)
        elif item.GetWidth() < w:
            item.SetWidth(w)
    for fld in fp.GetFields():
        if fld.GetLayer() in silk and fld.GetTextThickness() < w:
            fld.SetTextThickness(w)


def place(board):
    parts = {p[0]: p for p in G.PARTS}
    used = G.check()
    missing = set(parts) - set(PLACE)
    assert not missing, f"keine Position fuer {sorted(missing)}"

    nets = {}
    for name in G.NETS:
        ni = pcbnew.NETINFO_ITEM(board, name)
        board.Add(ni)
        nets[name] = ni

    # Offene Pins bekommen wie beim Abgleich aus dem Schaltplan ein eigenes Netz
    def nc_net(ref, num):
        left, right = K.SYMBOLS[K.symbol_for(ref, parts[ref][1])]
        pname = dict(left + right)[num]
        name = f"unconnected-({ref}-{pname}-Pad{num})"
        ni = pcbnew.NETINFO_ITEM(board, name)
        board.Add(ni)
        return ni

    import uuid
    for ref, (x, y, rot) in PLACE.items():
        _, val, fpid, descr, note = parts[ref]
        fp = load_fp(fpid)
        fp.SetReference(ref)
        fp.SetValue(val)
        fp.SetPosition(pt(x, y))
        fp.SetOrientationDegrees(rot)
        sym_uuid = str(uuid.uuid5(G.NS, ref))
        try:
            fp.SetPath(pcbnew.KIID_PATH("/" + sym_uuid))
            fp.SetSheetname("/")
            fp.SetSheetfile("musikbox-traeger.kicad_sch")
        except Exception as exc:  # aeltere Python-API
            print("Hinweis: Pfad nicht gesetzt:", exc)
        board.Add(fp)
        for pad in fp.Pads():
            key = (ref, pad.GetNumber())
            if key in used:
                pad.SetNet(nets[used[key]])
            elif key in G.UNCONNECTED:
                pad.SetNet(nc_net(*key))
        # Referenz klein und lesbar halten
        place_reference(fp, ref, x, y, rot)
        fp.Value().SetVisible(False)
        # Felder wie im Schaltplan, sonst meldet der Abgleich Abweichungen
        for key, text in (("Description", descr), ("Bezug", note)):
            fp.SetField(key, text)
            fld = fp.GetField(key)
            if fld is not None:
                fld.SetVisible(False)
                fld.SetLayer(pcbnew.F_Fab)
        fp.SetExcludedFromBOM(ref.startswith(("H", "TP")))
        widen_silk(fp)

    outline(board)
    for ref, (x0, y0, x1, y1, text) in MODULE_OUTLINES.items():
        for a, b in (((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)), ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))):
            add_segment(board, pcbnew.F_SilkS, a, b, SILK_W)
        add_text(board, text, (x0 + x1) / 2, y0 + 2.0, 1.0)
    for text, x, y, size, *rot in LABELS:
        add_text(board, text, x, y, size, *rot)
    for text, x, y, size in LABELS_BACK:
        add_text(board, text, x, y, size, layer=pcbnew.B_SilkS)
    add_keepouts(board)
    add_gnd_zones(board, nets["GND"])
    board.GetPlotOptions().SetSubtractMaskFromSilk(True)


def fill(board):
    board.BuildConnectivity()
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())


def fill_and_save(board, path):
    fill(board)
    pcbnew.SaveBoard(path, board)


# GND-Stitching: verbindet die GND-Flaechen oben und unten am Rand und bei den Modulen
VIA_D, VIA_DRILL = 0.8, 0.4
STITCH_NEAR = ("U1", "U2", "U3", "U4", "U5", "U6", "U7", "U8", "U9", "J3", "J4")
STITCH_CLEAR = 0.35      # Kupferabstand zu fremden Netzen (Regel 0,25 mm + Reserve)
STITCH_SPACING = 4.0     # Mindestabstand zwischen zwei Stitching-Vias
EDGE_INSET = 1.4         # Via-Mitte zum Platinenrand (Rand-Regel 0,3 mm + Radius + Reserve)


def stitch_candidates(board):
    pts = []

    def ring(x0, y0, x1, y1, step):
        n = max(1, int(round((x1 - x0) / step)))
        m = max(1, int(round((y1 - y0) / step)))
        for i in range(n + 1):
            x = x0 + (x1 - x0) * i / n
            pts.extend([(x, y0), (x, y1)])
        for j in range(1, m):
            y = y0 + (y1 - y0) * j / m
            pts.extend([(x0, y), (x1, y)])

    e = EDGE_INSET
    ring(X0 + e + 2.0, e, W - e - 2.0, H - e, 5.0)       # Platinenrand
    for fp in board.GetFootprints():
        if fp.GetReference() not in STITCH_NEAR:
            continue
        bb = fp.GetCourtyard(pcbnew.F_CrtYd).BBox()
        if fp.GetReference() in MODULE_OUTLINES:     # aufgestecktes Modul: um dessen Umriss herum
            x0, y0, x1, y1, _ = MODULE_OUTLINES[fp.GetReference()]
        else:
            x0, y0 = pcbnew.ToMM(bb.GetLeft()) - OX, pcbnew.ToMM(bb.GetTop()) - OY
            x1, y1 = pcbnew.ToMM(bb.GetRight()) - OX, pcbnew.ToMM(bb.GetBottom()) - OY
        for d in (1.5,):
            ring(x0 - d, y0 - d, x1 + d, y1 + d, 4.0)
    return pts


def add_stitching(board):
    gnd = board.FindNet("GND")
    r = mm(VIA_D / 2)
    clear = mm(STITCH_CLEAR)
    obstacles = []   # (Form, Abstand)
    for t in board.GetTracks():
        layers = (pcbnew.F_Cu, pcbnew.B_Cu) if t.GetClass() == "PCB_VIA" else (t.GetLayer(),)
        for layer in layers:
            obstacles.append((t.GetEffectiveShape(layer), clear))
        if t.GetClass() == "PCB_VIA":
            obstacles.append((t.GetEffectiveHoleShape(), mm(0.6)))
    for pad in board.GetPads():
        if pad.HasHole():
            obstacles.append((pad.GetEffectiveHoleShape(), mm(0.6)))     # Loch-zu-Loch >= 0,5 mm
        for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
            if pad.IsOnLayer(layer):
                obstacles.append((pad.GetEffectiveShape(layer), clear))
    # nicht unter Steckergehaeuse, DIP-Sockel und Bestueckungsdruck
    for fp in board.GetFootprints():
        if fp.GetReference().startswith(("J", "U5")):
            obstacles.append((fp.GetCourtyard(pcbnew.F_CrtYd), mm(0.2)))
        for item in list(fp.GraphicalItems()) + [f for f in fp.GetFields() if f.IsVisible()]:
            if item.GetLayer() in (pcbnew.F_SilkS, pcbnew.B_SilkS):
                obstacles.append((item.GetEffectiveShape(item.GetLayer()), mm(0.4)))
    for d in board.GetDrawings():
        if d.GetLayer() in (pcbnew.F_SilkS, pcbnew.B_SilkS):
            obstacles.append((d.GetEffectiveShape(d.GetLayer()), mm(0.4)))

    placed = []
    for x, y in stitch_candidates(board):
        if not (X0 + EDGE_INSET <= x <= W - EDGE_INSET and EDGE_INSET <= y <= H - EDGE_INSET):
            continue
        # abgerundete Ecken
        cx, cy = min(max(x, X0 + R_CORNER), W - R_CORNER), min(max(y, R_CORNER), H - R_CORNER)
        if ((x - cx) ** 2 + (y - cy) ** 2) ** 0.5 > R_CORNER - EDGE_INSET:
            continue
        if any(k[0] - 1.0 <= x <= k[2] + 1.0 and k[1] - 1.0 <= y <= k[3] + 1.0 for k in ANTENNA_KEEPOUTS):
            continue
        if any((x - px) ** 2 + (y - py) ** 2 < STITCH_SPACING ** 2 for px, py in placed):
            continue
        circle = pcbnew.SHAPE_CIRCLE(pt(x, y), r)
        if any(shape.Collide(circle, c) for shape, c in obstacles):
            continue
        placed.append((x, y))

    vias = []
    for x, y in placed:
        v = pcbnew.PCB_VIA(board)
        v.SetPosition(pt(x, y))
        v.SetWidth(mm(VIA_D))
        v.SetDrill(mm(VIA_DRILL))
        v.SetNet(gnd)
        board.Add(v)
        vias.append(v)
    # nur Vias behalten, die oben und unten in gefuellter GND-Flaeche sitzen
    fill(board)
    zones = [z for z in board.Zones() if not z.GetIsRuleArea() and z.GetNetname() == "GND"]
    removed = 0
    for v in vias:
        pos = v.GetPosition()
        ok = all(any(z.IsOnLayer(layer) and z.HitTestFilledArea(layer, pos) for z in zones)
                 for layer in (pcbnew.F_Cu, pcbnew.B_Cu))
        if not ok:
            board.Remove(v)
            removed += 1
    print(f"GND-Stitching: {len(vias) - removed} Vias ({removed} ohne Flaeche auf beiden Seiten verworfen)")


def clip_silk(board):
    """Bestueckungsdruck-Linien dort wegschneiden, wo sie Pads oder Vias zu nahe kommen.

    JLCPCB-DFM: Druck ueber einer Bohrung ist ein Fehler, Druck < 0,2 mm am Pad eine Warnung. Die
    Bibliotheks-Footprints halten nur ~0,12 mm Abstand, und Freerouting setzt Vias auch unter Rahmen.
    Linien und Rechtecke werden abgetastet und in freie Stuecke zerlegt; Texte bleiben (siehe check_silk.py).
    """
    import math
    silk_to_cu = {pcbnew.F_SilkS: pcbnew.F_Cu, pcbnew.B_SilkS: pcbnew.B_Cu}
    obstacles = {pcbnew.F_Cu: [], pcbnew.B_Cu: []}     # (Form, Abstand, BBox)
    for t in board.GetTracks():
        if t.GetClass() == "PCB_VIA":
            for layer in obstacles:
                obstacles[layer].append((t.GetEffectiveShape(layer), mm(SILK_VIA_CLEAR), t.GetBoundingBox()))
    for pad in board.GetPads():
        for layer in obstacles:
            if pad.IsOnLayer(layer):
                obstacles[layer].append((pad.GetEffectiveShape(layer), mm(SILK_PAD_CLEAR), pad.GetBoundingBox()))
            elif pad.HasHole():
                obstacles[layer].append((pad.GetEffectiveHoleShape(), mm(0.3), pad.GetBoundingBox()))

    step = 0.05
    min_len = 0.3

    def free_runs(a, b, half_w, obs):
        ax, ay = pcbnew.ToMM(a.x), pcbnew.ToMM(a.y)
        bx, by = pcbnew.ToMM(b.x), pcbnew.ToMM(b.y)
        length = math.hypot(bx - ax, by - ay)
        n = max(2, int(math.ceil(length / step)) + 1)
        reach = mm(half_w + SILK_PAD_CLEAR + 0.5)
        box = pcbnew.BOX2I(pcbnew.VECTOR2I(min(a.x, b.x) - reach, min(a.y, b.y) - reach),
                           pcbnew.VECTOR2I(abs(b.x - a.x) + 2 * reach, abs(b.y - a.y) + 2 * reach))
        near = [(s, c) for s, c, bb in obs if box.Intersects(bb)]
        if not near:
            return None
        pts = [(ax + (bx - ax) * i / (n - 1), ay + (by - ay) * i / (n - 1)) for i in range(n)]
        ok = []
        for x, y in pts:
            circle = pcbnew.SHAPE_CIRCLE(pcbnew.VECTOR2I(mm(x), mm(y)), mm(half_w))
            ok.append(not any(s.Collide(circle, c) for s, c in near))
        if all(ok):
            return None
        runs, i = [], 0
        while i < n:
            if ok[i]:
                j = i
                while j + 1 < n and ok[j + 1]:
                    j += 1
                (x0, y0), (x1, y1) = pts[i], pts[j]
                if math.hypot(x1 - x0, y1 - y0) >= min_len:
                    runs.append(((x0, y0), (x1, y1)))
                i = j + 1
            else:
                i += 1
        return runs

    def edges(item):
        if item.GetShape() == pcbnew.SHAPE_T_SEGMENT:
            return [(item.GetStart(), item.GetEnd())]
        filled = getattr(item, "IsSolidFill", None) or getattr(item, "IsFilled", lambda: False)   # KiCad 10 / aelter
        if item.GetShape() == pcbnew.SHAPE_T_RECT and not filled():
            s, e = item.GetStart(), item.GetEnd()
            c = [s, pcbnew.VECTOR2I(e.x, s.y), e, pcbnew.VECTOR2I(s.x, e.y)]
            return [(c[i], c[(i + 1) % 4]) for i in range(4)]
        return None

    clipped = 0
    owners = [(board, list(board.GetDrawings()))] + [(fp, list(fp.GraphicalItems())) for fp in board.GetFootprints()]
    for owner, items in owners:
        for item in items:
            if not isinstance(item, pcbnew.PCB_SHAPE) or item.GetLayer() not in silk_to_cu:
                continue
            segs = edges(item)
            if not segs:
                continue
            obs = obstacles[silk_to_cu[item.GetLayer()]]
            half_w = pcbnew.ToMM(item.GetWidth()) / 2
            result, changed = [], False
            for a, b in segs:
                runs = free_runs(a, b, half_w, obs)
                if runs is None:
                    result.append(((pcbnew.ToMM(a.x), pcbnew.ToMM(a.y)), (pcbnew.ToMM(b.x), pcbnew.ToMM(b.y))))
                else:
                    result.extend(runs)
                    changed = True
            if not changed:
                continue
            layer, width = item.GetLayer(), item.GetWidth()
            owner.Remove(item)
            for (x0, y0), (x1, y1) in result:
                s = pcbnew.PCB_SHAPE(owner)
                s.SetShape(pcbnew.SHAPE_T_SEGMENT)
                s.SetStart(pcbnew.VECTOR2I(mm(x0), mm(y0)))
                s.SetEnd(pcbnew.VECTOR2I(mm(x1), mm(y1)))
                s.SetLayer(layer)
                s.SetWidth(width)
                owner.Add(s)
            clipped += 1
    print(f"Bestueckungsdruck: {clipped} Linien an Pads/Vias gekuerzt")


def nudge_texts(board):
    """Bauteiltexte, die nach dem Routing ueber einer Bohrung oder zu nah an einem Pad liegen, verschieben.

    Freerouting setzt Vias auch unter Referenzen. Gesucht wird spiralfoermig bis 3 mm um die alte Lage,
    mit denselben Abstaenden wie check_silk.py (Bohrung 0,3 mm, Pad-Kupfer 0,2 mm).
    """
    import math
    holes, pads = [], {pcbnew.F_Cu: [], pcbnew.B_Cu: []}
    for t in board.GetTracks():
        if t.GetClass() == "PCB_VIA":
            # Bohrung direkt aus Lage und Durchmesser: bei frisch importierten Vias ist die Lochform noch leer
            holes.append(pcbnew.SHAPE_CIRCLE(t.GetPosition(), t.GetDrillValue() // 2))
    for pad in board.GetPads():
        if pad.HasHole():
            holes.append(pad.GetEffectiveHoleShape())
        for layer in pads:
            if pad.IsOnLayer(layer):
                pads[layer].append(pad.GetEffectiveShape(layer))
    silk_to_cu = {pcbnew.F_SilkS: pcbnew.F_Cu, pcbnew.B_SilkS: pcbnew.B_Cu}

    def blocked(item):
        shape = item.GetEffectiveShape(item.GetLayer())
        return (any(shape.Collide(h, mm(0.3)) for h in holes)
                or any(shape.Collide(p, mm(SILK_PAD_CLEAR)) for p in pads[silk_to_cu[item.GetLayer()]]))

    offsets = [(0.0, 0.0)]
    for r in [0.25 * i for i in range(1, 13)]:
        offsets += [(r * math.cos(math.radians(a)), r * math.sin(math.radians(a))) for a in range(0, 360, 30)]
    moved, stuck = 0, []
    owners = [(fp.GetReference(), [f for f in fp.GetFields() if f.IsVisible()]
               + [g for g in fp.GraphicalItems() if isinstance(g, pcbnew.PCB_TEXT)]) for fp in board.GetFootprints()]
    owners.append(("Platine", [d for d in board.GetDrawings() if isinstance(d, pcbnew.PCB_TEXT)]))
    for owner, texts in owners:
        for txt in texts:
            if txt.GetLayer() not in silk_to_cu or not blocked(txt):
                continue
            home = txt.GetPosition()
            for dx, dy in offsets[1:]:
                txt.SetPosition(pcbnew.VECTOR2I(home.x + mm(dx), home.y + mm(dy)))
                if not blocked(txt):
                    moved += 1
                    break
            else:
                txt.SetPosition(home)
                stuck.append(f"{owner} '{txt.GetShownText(False)}'")
    print(f"Bestueckungsdruck: {moved} Texte von Bohrungen/Pads weggeschoben"
          + (f", kein Platz fuer {', '.join(stuck)}" if stuck else ""))


def enable_teardrops(board):
    """Teardrops an allen durchkontaktierten Pads und Vias aktivieren (mechanische Stabilitaet beim Handloeten,
    Fertigungsreserve gegen Restring-Ausbruch bei JLCPCB und Vermeidung spitzer Winkel am Pad-Uebergang)."""
    for pad in board.GetPads():
        if pad.HasHole():
            pad.SetTeardropsEnabled(True)
    for t in board.GetTracks():
        if t.GetClass() == "PCB_VIA":
            t.SetTeardropsEnabled(True)


def main():
    step = sys.argv[1] if len(sys.argv) > 1 else "place"
    if step == "place":
        board = pcbnew.NewBoard(PCB)
        place(board)
        clip_silk(board)
        fill_and_save(board, PCB)
        print(f"Platine geschrieben: {PCB}")
    elif step == "dsn":
        board = pcbnew.LoadBoard(PCB)
        # GND-Flaechen nicht exportieren: sonst behandelt Freerouting GND als Ebene und laesst GND-Pads
        # unverbunden, die spaeter von Signalbahnen eingeschlossen sind. So bekommt GND echte Bahnen,
        # die Flaechen kommen beim SES-Import dazu. (Board wird hier nicht gespeichert.)
        for z in list(board.Zones()):
            if not z.GetIsRuleArea():
                board.Remove(z)
        ok = pcbnew.ExportSpecctraDSN(board, DSN)
        print("DSN exportiert" if ok else "DSN-Export fehlgeschlagen", DSN)
    elif step == "ses":
        board = pcbnew.LoadBoard(PCB)
        try:
            ok = pcbnew.ImportSpecctraSES(board, SES)
        except TypeError:
            raise SystemExit("Diese KiCad-Version importiert SES nur in der Oberflaeche: "
                             "Leiterplatten-Editor -> Datei -> Importieren -> Specctra-Sitzung")
        if not ok or not any(t.GetClass() != "PCB_VIA" for t in board.GetTracks()):
            raise SystemExit("SES-Import fehlgeschlagen (keine Leiterbahnen importiert)")
        add_stitching(board)
        enable_teardrops(board)
        clip_silk(board)
        nudge_texts(board)
        fill_and_save(board, PCB)
        print(f"Leiterbahnen importiert, GND-Stitching und Teardrops gesetzt, Flaechen gefuellt: {PCB}")
    elif step == "stitch":   # nur Stitching-Vias neu setzen (z. B. nach Handrouting)
        board = pcbnew.LoadBoard(PCB)
        gnd = board.FindNet("GND").GetNetCode()
        for t in list(board.GetTracks()):
            if t.GetClass() == "PCB_VIA" and t.GetNetCode() == gnd:
                board.Remove(t)
        add_stitching(board)
        enable_teardrops(board)
        clip_silk(board)
        nudge_texts(board)
        fill_and_save(board, PCB)
    elif step == "silk":     # nur Bestueckungsdruck nachbessern, Leiterbahnen bleiben
        board = pcbnew.LoadBoard(PCB)
        clip_silk(board)
        nudge_texts(board)
        fill_and_save(board, PCB)
    else:
        raise SystemExit("Schritt: place | dsn | ses | stitch | silk")


if __name__ == "__main__":
    main()

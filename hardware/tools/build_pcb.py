#!/usr/bin/env python3
"""Baut die Platine musikbox-traeger.kicad_pcb mit dem Python von KiCad (Modul pcbnew).

Aufruf unter Windows (KiCad 9):
  "C:\\Program Files\\KiCad\\9.0\\bin\\python.exe" hardware\\tools\\build_pcb.py

Schritte:
  place    Footprints aus den KiCad-Bibliotheken laden, platzieren, Netze zuweisen,
           Umriss, Bohrungen, Sperrflaeche unter der Antenne, Beschriftung -> .kicad_pcb
  dsn      Specctra-DSN fuer den Autorouter (Freerouting) exportieren
  ses      geroutete Leiterbahnen (.ses) importieren, GND-Flaechen fuellen, speichern
Ohne Argument: nur "place".

Koordinaten in mm, Platinenecke oben links = (0, 0), Platine 100 x 80 mm.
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
W, H, R_CORNER = 100.0, 80.0, 2.0

# Ref: (x, y, Drehung in Grad gegen den Uhrzeigersinn)
PLACE = {
    # ESP32-S3-DevKitC-1: J1 bei x=10, J3 bei x=35,4; Antenne ragt oben ueber den Rand
    "U1": (10.0, 2.0, 0),
    # Unter dem DevKit, Spalte A (Signale von J1): Pull-ups und Entprellung
    "R11": (20.62, 17.0, 180), "C11": (13.0, 20.0, 0),
    "R12": (20.62, 23.0, 180), "C12": (13.0, 26.0, 0),
    "R9": (20.62, 29.0, 180), "C9": (13.0, 32.0, 0),
    "R10": (20.62, 35.0, 180), "C10": (13.0, 38.0, 0),
    "R8": (20.62, 44.0, 180), "C8": (13.0, 47.0, 0),
    # Spalte B (Signale von J3): Akku-Teiler, Pull-ups SD, 5-V-Freigabe
    "R1": (24.5, 6.0, 0), "R2": (32.12, 9.0, 180), "C7": (32.12, 12.0, 180),
    "R13": (24.5, 15.0, 0), "R3": (32.12, 18.0, 180), "R6": (24.5, 21.0, 0),
    "R7": (24.5, 24.0, 0), "R5": (32.12, 27.0, 180),
    # Stromversorgung oben rechts
    "U2": (46.0, 18.0, 90), "U3": (61.0, 18.0, 90),
    "C5": (46.0, 23.0, 0), "C6": (46.0, 26.0, 0),
    "C3": (63.5, 24.0, 0), "C2": (74.0, 12.0, 0),
    "J1": (78.0, 4.0, 0), "J2": (86.0, 4.0, 90),
    "TP1": (85.0, 20.0, 0), "TP2": (88.7, 20.0, 0), "TP3": (92.4, 20.0, 0), "TP4": (96.1, 20.0, 0),
    # Verstaerker (Modul ragt nach oben bis y = 30)
    "U4": (44.0, 50.0, 90), "C1": (64.5, 56.5, 0), "JP2": (50.0, 55.0, 90),
    # LED-Pegelwandler
    "U5": (74.0, 28.0, 0), "C4": (77.0, 24.5, 0), "R4": (81.5, 47.0, 0),
    # Stecker rechter Rand (Pins nach unten)
    "J5": (96.0, 30.0, 270), "J8": (96.0, 41.0, 270), "J9": (96.0, 60.0, 270),
    "R14": (81.0, 64.0, 0), "R15": (81.0, 67.0, 0),
    # Stecker unterer Rand
    "J6": (11.0, 74.0, 0), "J7": (25.0, 74.0, 0), "J3": (44.0, 74.0, 90), "JP1": (40.0, 64.0, 90),
    "J4": (64.0, 74.0, 0), "J10": (80.0, 74.0, 0),
    # Befestigung
    "H1": (4.0, 4.0, 0), "H2": (96.0, 4.0, 0), "H3": (4.0, 76.0, 0), "H4": (96.0, 76.0, 0),
}

# Platz fuer aufgesteckte Module (Bestueckungsdruck): Ref -> (x0, y0, x1, y1, Text)
MODULE_OUTLINES = {
    "U2": (43.0, 4.5, 56.6, 19.6, "U2 S7V8F3 3,3 V"),
    "U3": (58.0, 4.5, 71.6, 19.6, "U3 U1V11F5 5 V"),
    "U4": (42.0, 30.5, 61.2, 51.6, "U4 MAX98357A"),
}

LABELS = [  # (Text, x, y, Groesse[, Drehung])  Steckerbeschriftung enthaelt die Referenz
    ("J1 AKKU P+ P-", 79.2, 9.6, 0.8),
    ("J2 SCHALTER", 87.3, 7.0, 0.8),
    ("J3 RFID", 49.0, 66.9, 1.0),
    ("J4 SD 3V3 G CLK CMD D0", 69.0, 69.6, 0.8),
    ("J5 LED 5V DIN G", 91.0, 32.5, 0.8, 90),
    ("J8 5V G BCK DIN LCK SCK", 91.0, 47.25, 0.8, 90),
    ("J9 L G R", 91.0, 62.5, 0.8, 90),
    ("J10 KOPFH L R G DET", 83.75, 69.6, 0.8),
    ("J6 PLAY NEXT PREV G", 14.75, 69.6, 0.8),
    ("J7 DREH A C B", 27.5, 69.6, 0.8),
    ("JP1 3V3 RFID", 41.3, 61.4, 0.8),
    ("JP2 12dB", 51.3, 57.6, 0.8),
    ("VSYS 3V3 5V GND", 90.55, 23.0, 0.8),
    ("ANTENNE: kein Kupfer", 23.0, 0.9, 0.8),
]
# Rueckseite (gespiegelt), dort ist Platz
LABELS_BACK = [
    ("Musikbox Traeger v1.0", 66.0, 61.5, 1.5),
    ("github.com/matteotrachsel/Einot", 66.0, 64.0, 1.0),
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


def add_segment(board, layer, a, b, width=0.12):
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
    t.SetTextThickness(mm(max(0.12, size * 0.15)))
    board.Add(t)


def outline(board):
    r, e = R_CORNER, pcbnew.Edge_Cuts
    add_segment(board, e, (r, 0), (W - r, 0), 0.1)
    add_segment(board, e, (W, r), (W, H - r), 0.1)
    add_segment(board, e, (W - r, H), (r, H), 0.1)
    add_segment(board, e, (0, H - r), (0, r), 0.1)
    add_arc(board, e, (r, r), (0, r), 90, 0.1)
    add_arc(board, e, (W - r, r), (W - r, 0), 90, 0.1)
    add_arc(board, e, (W - r, H - r), (W, H - r), 90, 0.1)
    add_arc(board, e, (r, H - r), (r, H), 90, 0.1)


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
    for cx, cy, a0 in ((W - r, r, 270), (W - r, H - r, 0), (r, H - r, 90), (r, r, 180)):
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
        z.SetMinThickness(mm(0.25))
        z.SetThermalReliefGap(mm(0.5))
        z.SetThermalReliefSpokeWidth(mm(0.5))
        z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
        z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
        zone_points(z, rect)
        board.Add(z)


def add_keepout(board):
    """Kein Kupfer unter der Antenne des DevKits (ragt ueber den oberen Rand)."""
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
    z.SetZoneName("Antenne")
    zone_points(z, [(8.0, 0.0), (38.0, 0.0), (38.0, 0.8), (8.0, 0.8)])
    board.Add(z)


def place_reference(fp, ref, x, y, rot):
    """Referenz auf den Bauteilkoerper legen, damit sie weder Pads noch Nachbarn ueberdeckt.
    Stecker, Jumper, Module und Bohrungen sind in LABELS/MODULE_OUTLINES beschriftet."""
    t = fp.Reference()
    t.SetTextSize(pcbnew.VECTOR2I(mm(0.9), mm(0.9)))
    t.SetTextThickness(mm(0.15))
    if ref.startswith(("J", "H", "U2", "U3", "U4")):
        t.SetVisible(False)
        return
    import math
    pads = list(fp.Pads())
    cx = sum(pcbnew.ToMM(p.GetPosition().x) for p in pads) / len(pads) - OX
    cy = sum(pcbnew.ToMM(p.GetPosition().y) for p in pads) / len(pads) - OY
    if ref.startswith("TP"):
        cy -= 2.3                      # ueber dem Messpunkt
    elif str(fp.GetFPID().GetLibItemName()).startswith("CP_Radial"):
        d = float(str(fp.GetFPID().GetLibItemName()).split("_D")[1].split("mm")[0])
        cy += d / 2 + 0.9              # unter dem Kreis (im Kreis liegt die Polaritaetsschraffur)
    t.SetPosition(pt(cx, cy))
    t.SetTextAngle(pcbnew.EDA_ANGLE(90 if ref == "U5" else 0, pcbnew.DEGREES_T))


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

    outline(board)
    for ref, (x0, y0, x1, y1, text) in MODULE_OUTLINES.items():
        for a, b in (((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)), ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))):
            add_segment(board, pcbnew.F_SilkS, a, b, 0.12)
        add_text(board, text, (x0 + x1) / 2, y0 + 2.0, 1.0)
    for text, x, y, size, *rot in LABELS:
        add_text(board, text, x, y, size, *rot)
    for text, x, y, size in LABELS_BACK:
        add_text(board, text, x, y, size, layer=pcbnew.B_SilkS)
    add_keepout(board)
    add_gnd_zones(board, nets["GND"])


def fill_and_save(board, path):
    board.BuildConnectivity()
    filler = pcbnew.ZONE_FILLER(board)
    filler.Fill(board.Zones())
    pcbnew.SaveBoard(path, board)


def main():
    step = sys.argv[1] if len(sys.argv) > 1 else "place"
    if step == "place":
        board = pcbnew.NewBoard(PCB)
        place(board)
        fill_and_save(board, PCB)
        print(f"Platine geschrieben: {PCB}")
    elif step == "dsn":
        board = pcbnew.LoadBoard(PCB)
        ok = pcbnew.ExportSpecctraDSN(board, DSN)
        print("DSN exportiert" if ok else "DSN-Export fehlgeschlagen", DSN)
    elif step == "ses":
        board = pcbnew.LoadBoard(PCB)
        try:
            ok = pcbnew.ImportSpecctraSES(board, SES)
        except TypeError:
            raise SystemExit("Diese KiCad-Version importiert SES nur in der Oberflaeche: "
                             "Leiterplatten-Editor -> Datei -> Importieren -> Specctra-Sitzung")
        if not ok:
            raise SystemExit("SES-Import fehlgeschlagen")
        fill_and_save(board, PCB)
        print(f"Leiterbahnen importiert, Flaechen gefuellt: {PCB}")
    else:
        raise SystemExit("Schritt: place | dsn | ses")


if __name__ == "__main__":
    main()

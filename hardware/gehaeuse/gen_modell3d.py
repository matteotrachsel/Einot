#!/usr/bin/env python3
"""Vollstaendiges 3D-Modell der Musikbox als STEP: Gehaeuse, Traegerplatine, alle Module und alle Kabel.

Erzeugt nichts Neues an Massen, sondern setzt die vorhandenen Quellen zusammen:
  gen_gehaeuse.py                Platten mit Bohrungen/Taschen, Lage der Einbauteile
  ../kicad/*.kicad_pcb           Lage und Drehung jedes Bauteils, Lage jedes Pads
  ../tools/gen_netlist.py        Modulplaetze, Netz je Steckerpin
  KiCad packages3D (GitLab)      STEP-Modelle der THT-Bauteile (werden geladen und zwischengespeichert)
Nur hier festgelegt: Kabelwege, Litzenfarben und die vereinfachten Koerper der Fertigmodule.

Aufruf:  pip install build123d
         python gen_modell3d.py [ziel.step] [--check]
--check misst jede Litze gegen alle Bauteile und die anderen Litzen und sucht Durchdringungen der Bauteile (ca. 30 s).

Koordinaten wie in gen_gehaeuse.py: x links -> rechts, y vorne -> hinten, z unten -> oben, mm.
"""
import ast
import copy
import itertools
import math
import os
import re
import sys
import urllib.parse
import urllib.request

from build123d import (Align, Axis, Box, Circle, Color, Compound, Cone, Cylinder, Edge, Location, Plane, Polygon,
                       Pos, RectangleRounded, RegularPolygon, Rot, Sphere, Text, Vector, export_step,
                       extrude, fillet, import_step, revolve, sweep)

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..", "tools")]
import gen_gehaeuse as G  # noqa: E402
import gen_netlist as N  # noqa: E402

PCB_FILE = os.path.join(HERE, "..", "kicad", "musikbox-traeger.kicad_pcb")
CACHE = os.environ.get("KICAD_3D_CACHE", os.path.join(os.path.expanduser("~"), ".cache", "einot-kicad-3d"))
KICAD_3D_URL = "https://gitlab.com/kicad/libraries/kicad-packages3D/-/raw/9.0.0/"
SHEET = 50.0                       # Platinenecke auf dem KiCad-Blatt (OX, OY in build_pcb.py)

T, H, D, W = G.T, G.H, G.D, G.W
XI, YI, ZI = G.XI, G.YI, G.Z_TOP_IN
ZT = G.PCB_Z + 1.6                 # Oberseite Platine
ZS = ZT + 8.5                      # Oberkante Buchsenleisten
ZM = ZS + 2.5                      # Unterseite aufgesteckter Module (Kunststoff der Stiftleiste 2,5)
MIN = (Align.CENTER, Align.CENTER, Align.MIN)

BIRCH, BIRCH2, BEECH = "#e0bd8a", "#d3a86c", "#c98f55"
PCB_GREEN, PCB_BLACK, PCB_BLUE, PCB_VIOLET = "#1f7a4d", "#2c2f36", "#2458b0", "#6a3a9c"
STEEL, BRASS, GOLD, BLACK, WHITE = "#b9bec5", "#c9a24b", "#d9b24a", "#3a3a3d", "#f3f0e6"


# ---------------------------------------------------------------- Baum: Baugruppe -> Bauteil -> Koerper
def leaf(shape, color, label=""):
    """Ein Koerper einer Farbe. Mehrere Solids bleiben ein Compound."""
    sol = shape.solids()
    s = sol[0] if len(sol) == 1 else Compound(children=[], label=label) if not sol else Compound(sol)
    s.color, s.label = Color(color), label
    return s


def part(name, *bodies):
    """bodies: (Koerperbezeichnung, Form, Farbe). Ein Koerper -> direkt das Bauteil."""
    if len(bodies) == 1:
        return leaf(bodies[0][1], bodies[0][2], name)
    return Compound(label=name, children=[leaf(s, c, f"{name}: {b}") for b, s, c in bodies])


def group(name, parts):
    return Compound(label=name, children=list(parts))


def bx(x0, y0, z0, x1, y1, z1):
    return Pos((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2) * Box(abs(x1 - x0), abs(y1 - y0), abs(z1 - z0))


def rod(p, axis, d, length, d_in=0.0):
    """Zylinder/Rohr ab Fusspunkt p entlang +-x, +-y, +-z (length darf negativ sein)."""
    rot = {"x": Rot(0, 90, 0), "y": Rot(-90, 0, 0), "z": Rot(0, 0, 0)}[axis]
    q = list(p)
    if length < 0:
        q["xyz".index(axis)] += length
    s = Cylinder(d / 2, abs(length), align=MIN)
    if d_in:
        s -= Cylinder(d_in / 2, abs(length), align=MIN)
    return Pos(*q) * rot * s


def screw(p, direction, d, length, head_d, csk=True):
    """Schraube: Kopfoberkante bei p, Spitze in Richtung direction (Einheitsvektor)."""
    pl = Plane(origin=p, z_dir=direction)
    hh = (head_d - d) / 2 if csk else d * 0.7
    if csk:
        s = Cone(head_d / 2, d / 2, hh, align=MIN) + Pos(0, 0, hh) * Cylinder(d / 2, length - hh, align=MIN)
    else:
        s = Pos(0, 0, -hh) * Cylinder(head_d / 2, hh, align=MIN) + Cylinder(d / 2, length, align=MIN)
    s -= Pos(0, 0, 0 if csk else -hh) * Cylinder(d * 0.35, hh * 0.6, align=MIN)
    return pl * s


# ---------------------------------------------------------------- Gehaeuse
def panel_solid(p):
    """Platte lokal: u, v wie von aussen gesehen, Aussenflaeche bei w = 0, innen bei w = -T."""
    s = Pos(p.w / 2, p.h / 2, -T / 2) * Box(p.w, p.h, T)
    tools = []
    for f in p.features:
        if f["type"] == "falz":
            x0 = -1 if f["edge"] == "links" else p.w - f["w"]
            tools.append(bx(x0, -1, -T - 1, x0 + f["w"] + 1, p.h + 1, -T + f["depth"]))
            continue
        if "pocket" not in f:
            z0, z1 = -T - 1, 1
        elif f["pocket"] == "aussen":
            z0, z1 = -f["depth"], 1
        else:
            z0, z1 = -T - 1, -T + f["depth"]
        prof = Circle(f["d"] / 2) if f["type"] == "circle" else RectangleRounded(f["w"], f["h"], min(f["r"], f["w"] / 2 - .01, f["h"] / 2 - .01))
        tools.append(Pos(f["u"], f["v"], z0) * extrude(prof, z1 - z0))
        if p.key == "boden" and "pocket" not in f:          # Senkung fuer Senkkopfschrauben
            hd = 7.4 if f["d"] > 3.9 else 6.4
            tools.append(Pos(f["u"], f["v"], -(hd - f["d"]) / 2) * Cone(f["d"] / 2, hd / 2 + 0.01, (hd - f["d"]) / 2 + 0.01, align=MIN))
    s = s.cut(*tools)
    if p.key == "deckel":                                     # obere Aussenkante R6 (nach dem Aufleimen)
        s = fillet([e for e in s.edges() if abs(e.center().Z) < 1e-6 and abs(e.length - p.w) < 1e-3], 6.0)
    if p.key in ("front", "rueck"):
        s = fillet([e for e in s.edges() if abs(e.center().Z) < 1e-6 and abs(e.length - p.h) < 1e-3], 2.0)
    return Plane(origin=p.origin, x_dir=p.U, z_dir=p.N) * s


def enclosure():
    tint = {"deckel": BIRCH, "boden": BIRCH2, "links": BIRCH2, "rechts": BIRCH2}
    walls = [part(p.name.replace("ü", "ue"), ("Platte", panel_solid(p), tint.get(p.key, BIRCH))) for p in G.build_panels()]
    c = XI - G.POST / 2
    posts, sc = [], []
    for sx in (-1, 1):
        for sy in (-1, 1):
            b = Pos(sx * c, sy * c, (T + ZI) / 2) * Box(G.POST, G.POST, ZI - T)
            e = [e for e in b.edges() if abs(e.length - (ZI - T)) < 1e-3 and e.center().X * sx > c and e.center().Y * sy > c]
            posts.append(part(f"Eckleiste {'hinten' if sy > 0 else 'vorne'} {'rechts' if sx > 0 else 'links'}",
                              ("Leiste", b.chamfer(1.0, None, e), BEECH)))
            sc.append(part("Bodenschraube 3,5x25", ("Schraube", screw((sx * c, sy * c, 0.05), (0, 0, 1), 3.5, 25, 7), STEEL)))
    feet = [part("Gummifuss", ("Fuss", rod((x, y, 0), "z", 15, -4), BLACK)) for x, y in G.FEET]
    return group("Gehaeuse", walls + posts + sc + feet)


# ---------------------------------------------------------------- KiCad-Platine lesen
def sexpr(text):
    root, stack = [], []
    cur = root
    for m in re.finditer(r'"((?:[^"\\]|\\.)*)"|([()])|([^\s()"]+)', text):
        q, par, atom = m.groups()
        if par == "(":
            new = []
            cur.append(new)
            stack.append(cur)
            cur = new
        elif par == ")":
            cur = stack.pop()
        else:
            cur.append(q if q is not None else atom)
    return root[0]


def find(node, key):
    return [c for c in node if isinstance(c, list) and c and c[0] == key]


DRILLS = []                       # (Ref, px, py, Bohrdurchmesser)


def read_board():
    """Ref -> dict(at=(bx, by, rot), pads={nr: (px, py, bohrung)}, model=Datei, name=Footprint)"""
    with open(PCB_FILE, encoding="utf-8") as fh:
        root = sexpr(fh.read())
    out = {}
    for fp in find(root, "footprint"):
        ref = next(p[2] for p in find(fp, "property") if p[1] == "Reference")
        at = [float(v) for v in find(fp, "at")[0][1:]] + [0.0]
        pads = {}
        for p in find(fp, "pad"):
            a = find(p, "at")[0]
            pads[p[1]] = (float(a[1]), float(a[2]))
            dr = find(p, "drill")
            if dr and not ref.startswith("H"):
                DRILLS.append((ref, float(a[1]), float(a[2]), max(float(v) for v in dr[0][1:] if re.match(r"[\d.]+$", str(v)))))
        mod = find(fp, "model")
        out[ref] = {"at": (at[0] - SHEET, at[1] - SHEET, at[2]), "pads": pads, "name": fp[1],
                    "model": mod[0][1].split("}/")[1] if mod else None}
    return out


BOARD = read_board()


def bw(x, y):
    """Platinenkoordinaten (y nach unten) -> Box."""
    return G.PX + x, G.PY - y


def fp_loc(ref, z=ZT):
    x, y, r = BOARD[ref]["at"]
    return Pos(*bw(x, y), z) * Rot(0, 0, r)


def pad(ref, n, z=ZT):
    px, py = BOARD[ref]["pads"][str(n)]
    return tuple((fp_loc(ref, z) * Pos(px, -py, 0)).position)


_models = {}


def kicad(path):
    if path not in _models:
        f = os.path.join(CACHE, os.path.basename(path))
        if not os.path.exists(f):
            os.makedirs(CACHE, exist_ok=True)
            with urllib.request.urlopen(KICAD_3D_URL + urllib.parse.quote(path)) as r, open(f, "wb") as fh:
                fh.write(r.read())
        _models[path] = import_step(f)
    return _models[path]


SOCK = "Connector_PinSocket_2.54mm.3dshapes/PinSocket_1x{:02d}_P2.54mm_Vertical.step"
VALUE = {p[0]: p[1] for p in N.PARTS}
KIND_COLOR = [("R_", "#d9c39a"), ("C_Disc", "#d08a3c"), ("CP_", "#34568f"), ("JST", WHITE), ("DIP", BLACK),
              ("IDC", BLACK), ("PinHeader", BLACK), ("PinSocket", BLACK)]
MODULE_NAME = {"U2": "Buchsenleiste U2", "U3": "Buchsenleiste U3", "U4": "Buchsenleiste U4"}


def board_labels():
    """Beschriftung aus build_pcb.py (LABELS) ohne pcbnew-Import."""
    with open(os.path.join(HERE, "..", "tools", "build_pcb.py"), encoding="utf-8") as fh:
        tree = ast.parse(fh.read())
    for n in tree.body:
        if isinstance(n, ast.Assign) and getattr(n.targets[0], "id", "") == "LABELS":
            return ast.literal_eval(n.value)
    return []


def carrier():
    x0, y0 = bw(G.PCB_X0, G.PCB_H)
    x1, y1 = bw(G.PCB_X1, 0)
    plate = Pos((x0 + x1) / 2, (y0 + y1) / 2, G.PCB_Z) * extrude(RectangleRounded(x1 - x0, y1 - y0, 2.0), 1.6)
    plate = plate.cut(*[Pos(*bw(*h), G.PCB_Z - 1) * Cylinder(1.6, 4, align=MIN) for h in G.PCB_HOLES])
    drills = [(tuple((fp_loc(ref) * Pos(px, -py, 0)).position), d) for ref, px, py, d in DRILLS]
    plate = plate.cut(*[Pos(x, y, G.PCB_Z - 1) * Cylinder(d / 2, 4, align=MIN) for (x, y, _), d in drills])
    silk = []
    for t in board_labels():
        if not re.match(r"[JU]\d", t[0]):                       # nur Stecker und Module, sonst wird die Datei riesig
            continue
        # weisses Schild mit ausgesparter Schrift: ein Koerper je Schild statt eines je Buchstabe
        txt = extrude(Text(" ".join(t[0].split()[:2]), font_size=1.7), 0.2)
        bb = txt.bounding_box()
        sign = Pos(bb.center().X, bb.center().Y, 0) * Box(bb.size.X + 1.0, bb.size.Y + 0.8, 0.06, align=MIN) - Pos(0, 0, -0.05) * txt
        silk.append((Pos(*bw(t[1], t[2]), ZT) * Rot(0, 0, t[4] if len(t) > 4 else 0) * max(sign.solids(), key=lambda q: q.volume)).solids()[0])
    out = [part("Traegerplatine 139,5x99,5", ("Leiterplatte", plate, PCB_GREEN), ("Beschriftung", Compound(silk), "#ffffff"))]
    for ref, f in sorted(BOARD.items(), key=lambda kv: (kv[0].rstrip("0123456789"), int(re.sub(r"\D", "", kv[0])))):
        if ref in ("U1", "U6"):
            n = 22 if ref == "U1" else 19
            m = kicad(SOCK.format(n))
            row = [fp_loc(ref) * Pos(BOARD[ref]["pads"][k][0], 0, 0) * m.solids()[0] for k in ("1", str(n + 1))]
            out.append(part(f"Buchsenleisten {ref} 2x1x{n}", ("Leisten", Compound(row), BLACK)))
        elif f["model"]:
            base = os.path.basename(f["model"])
            col = next(c for k, c in KIND_COLOR if base.startswith(k))
            name = MODULE_NAME.get(ref, f"{ref} {VALUE.get(ref, '')}")
            out.append(part(name, ("Koerper", fp_loc(ref) * copy.deepcopy(Compound(kicad(f["model"]).solids())), col)))
    for h in G.PCB_HOLES:
        x, y = bw(*h)
        out.append(part("Abstandsbolzen M3x10", ("Bolzen", Pos(x, y, T) * extrude(RegularPolygon(3.17, 6), 10) - rod((x, y, T), "z", 3, 10), BRASS)))
        out.append(part("Schraube M3x6", ("Schraube", screw((x, y, ZT), (0, 0, -1), 2.9, 5, 5.5, csk=False), STEEL)))
        out.append(part("Senkschraube M3x12", ("Schraube", screw((x, y, 0.05), (0, 0, 1), 2.9, 12, 6), STEEL)))
    return group("Traegerplatine", out)


# ---------------------------------------------------------------- Fertigmodule
def wroom(x0, y_ant, z, name):
    """ESP32-WROOM: 18 x 25,5, Antenne zeigt nach +y (Kante bei y_ant), lokal."""
    pcb = bx(x0, y_ant - 25.5, z, x0 + 18, y_ant, z + 0.8)
    can = bx(x0 + 1.1, y_ant - 24.6, z + 0.8, x0 + 16.9, y_ant - 7.0, z + 3.2)
    ant = []
    for i in range(6):                                       # Maeander der Leiterplattenantenne
        x = x0 + 2 + i * 2.4
        ant += [bx(x, y_ant - 5.2, z + 0.8, x + 0.5, y_ant - 1.0, z + 0.86)]
        yy = y_ant - 1.5 if i % 2 == 0 else y_ant - 5.2
        if i < 5:
            ant += [bx(x, yy, z + 0.8, x + 2.9, yy + 0.5, z + 0.86)]
    a = ant[0]
    for b in ant[1:]:
        a += b
    return [("Funkmodul", pcb, BLACK), ("Abschirmblech", can, STEEL), ("Antenne", a, GOLD)]


def usb_shell(cx, y, z, w, d, h, sgn=-1):
    """USB-Buchse, Oeffnung in Richtung sgn*y an der Kante y."""
    o = bx(cx - w / 2, y, z, cx + w / 2, y - sgn * d, z + h)
    return o - bx(cx - w / 2 + 0.4, y + sgn, z + 0.4, cx + w / 2 - 0.4, y - sgn * (d - 1.5), z + h - 0.4)


def button(cx, cy, z):
    return bx(cx - 2, cy - 1.5, z, cx + 2, cy + 1.5, z + 1.4), rod((cx, cy, z + 1.4), "z", 1.8, 0.6)


def place(loc, bodies):
    return [(b, loc * s, c) for b, s, c in bodies]


def modules():
    out = []
    # U1: lokal wie Footprint, y nach oben; Umriss 25,4 x 62,74 (gen_netlist.write_devkit_fp)
    z = ZM - ZT
    b = [("Leiterplatte", bx(-1.27, 6.5, z, 24.13, -56.24, z + 1.6), PCB_BLACK)]
    b += wroom(2.43, 6.5, z + 1.6, "S3")
    b += [("Stiftleisten", bx(-1.27, 1.27, z - 2.5, 1.27, -54.61, z) + bx(21.59, 1.27, z - 2.5, 24.13, -54.61, z), BLACK),
          ("USB-Buchsen", usb_shell(5.4, -56.6, z + 1.6, 9, 7.4, 3.2) + usb_shell(17.4, -56.6, z + 1.6, 9, 7.4, 3.2), STEEL)]
    b1, k1 = button(7.4, -45, z + 1.6)
    b2, k2 = button(15.4, -45, z + 1.6)
    b += [("Taster BOOT/RST", b1 + b2, STEEL), ("Tasterkappen", k1 + k2, BLACK),
          ("RGB-LED", bx(9.7, -38, z + 1.6, 13.1, -34.6, z + 3), WHITE),
          ("Regler", bx(4, -36, z + 1.6, 7.5, -29.5, z + 3.2), BLACK), ("USB-Seriell-Chip", bx(14.5, -36, z + 1.6, 18.5, -32, z + 2.5), BLACK)]
    out.append(part("U1 ESP32-S3-DevKitC-1 N16R8", *place(fp_loc("U1"), b)))
    # U6: Leiterplatte 28 breit, WROOM-32E ragt oben hinaus
    b = [("Leiterplatte", bx(-1.3, 1.6, z, 26.7, -49.02, z + 1.6), PCB_BLACK)]
    b += wroom(3.7, 7.0, z + 1.6, "32E")
    b += [("Stiftleisten", bx(-1.27, 1.27, z - 2.5, 1.27, -46.99, z) + bx(24.13, 1.27, z - 2.5, 26.67, -46.99, z), BLACK),
          ("USB-Buchse", usb_shell(12.7, -49.4, z + 1.6, 7.6, 5.6, 2.8), STEEL)]
    b1, k1 = button(4.6, -45.5, z + 1.6)
    b2, k2 = button(20.8, -45.5, z + 1.6)
    b += [("Taster EN/BOOT", b1 + b2, STEEL), ("Tasterkappen", k1 + k2, BLACK), ("Regler", bx(4, -30, z + 1.6, 7.5, -23.5, z + 3.2), BLACK),
          ("USB-Seriell-Chip", bx(12, -32, z + 1.6, 17, -27, z + 2.5), BLACK)]
    out.append(part("U6 ESP32-DevKitC V4 (Bluetooth)", *place(fp_loc("U6"), b)))

    # Pololu-Wandler und Verstaerker: Umrisse aus build_pcb.MODULE_OUTLINES
    def abs_box(x0, y0, x1, y1, z0, z1):
        (xa, ya), (xb, yb) = bw(x0, y0), bw(x1, y1)
        return bx(xa, ya, z0, xb, yb, z1)
    for ref, (x0, y0, x1, y1), name in (("U2", (44.1, 2.8, 55.5, 19.8), "Pololu S7V8F3 3,3 V"), ("U3", (59.1, 4.0, 70.5, 19.8), "Pololu U1V11F5 5 V")):
        cx = (x0 + x1) / 2
        out.append(part(f"{ref} {name}", ("Leiterplatte", abs_box(x0, y0, x1, y1, ZM, ZM + 1.6), PCB_BLUE),
                        ("Stiftleiste", abs_box(cx - 5.08, 16.73, cx + 5.08, 19.27, ZS, ZM), BLACK),
                        ("Spule", abs_box(cx - 2.2, 5.2, cx + 2.2, 9.6, ZM + 1.6, ZM + 4.1), "#5a5d63"),
                        ("Regler-IC", abs_box(cx - 1.5, 10.8, cx + 1.5, 13.8, ZM + 1.6, ZM + 2.5), BLACK),
                        ("Kondensatoren", abs_box(x0 + 0.8, 10.5, x0 + 2.4, 13.7, ZM + 1.6, ZM + 3) + abs_box(x1 - 2.4, 10.5, x1 - 0.8, 13.7, ZM + 1.6, ZM + 3), "#c9a77a")))
    (tx, ty), zu = bw(51.65, 37.0), ZM + 1.6
    term = bx(tx - 3.5, ty - 3.2, zu, tx + 3.5, ty + 3.2, zu + 8.5)
    term = term.cut(*[rod((tx + s, ty + 4, zu + 3), "y", 2.2, -5) for s in (-1.75, 1.75)])
    out.append(part("U4 MAX98357A Verstaerker", ("Leiterplatte", abs_box(42.1, 33.5, 61.2, 52.0, ZM, zu), PCB_BLUE),
                    ("Stiftleiste", abs_box(42.7, 48.73, 60.5, 51.27, ZS, ZM), BLACK), ("Lautsprecherklemme", term, "#2f6fd0"),
                    ("Klemmschrauben", rod((tx - 1.75, ty, zu + 8.5), "z", 2.4, 0.3) + rod((tx + 1.75, ty, zu + 8.5), "z", 2.4, 0.3), STEEL),
                    ("Verstaerker-IC", abs_box(50.1, 42.5, 53.2, 45.6, zu, zu + 0.9), BLACK)))

    # Pad-Module: aufgeklebt im Umriss (gen_netlist.PAD_MODULES)
    for ref, key, col, name in (("U7", "Modul_TP5000", "#b03a3a", "TP5000 Lader 3,6 V"), ("U8", "Modul_Schutz_1S", PCB_BLUE, "Schutzplatine 1S LiFePO4"),
                                ("U9", "Modul_PCM5102", PCB_VIOLET, "DAC PCM5102A")):
        w, h, left, right, _ = N.PAD_MODULES[key]
        cy = -(max(len(left), len(right)) - 1) * 2.54 / 2
        zb = 2.6                                              # Oberseite Modul ueber der Traegerplatine
        b = [("Klebeband", bx(4.3, cy - h / 2 + 2, 0.05, 0.3 + w, cy + h / 2 - 2, 1), "#e8e8e8"), ("Leiterplatte", bx(2.3, cy - h / 2, 1, 2.3 + w, cy + h / 2, zb), col)]
        pads = [bx(2.6, cy + (len(left) - 1) * 1.27 - i * 2.54 - 0.8, zb, 4.4, cy + (len(left) - 1) * 1.27 - i * 2.54 + 0.8, zb + 0.05) for i in range(len(left))]
        pads += [bx(0.2 + w, cy + (len(right) - 1) * 1.27 - i * 2.54 - 0.8, zb, 2 + w, cy + (len(right) - 1) * 1.27 - i * 2.54 + 0.8, zb + 0.05) for i in range(len(right))]
        b.append(("Loetpads", Compound(pads), GOLD))
        mx = 2.3 + w / 2
        if ref == "U7":
            b += [("Lade-IC TP5000", bx(mx - 2, cy - 2, zb, mx + 2, cy + 2, zb + 0.9), BLACK), ("Spule", bx(mx + 3.5, cy - 3.2, zb, mx + 9.7, cy + 3.2, zb + 3), "#5a5d63"),
                  ("Lade-LEDs", bx(mx - 8, cy + 6, zb, mx - 6.4, cy + 6.8, zb + 0.7) + bx(mx - 4, cy + 6, zb, mx - 2.4, cy + 6.8, zb + 0.7), "#ff6a4d")]
        elif ref == "U8":
            b += [("MOSFETs", bx(mx - 6, cy - 2.2, zb, mx - 1, cy + 2.2, zb + 1.1) + bx(mx + 1, cy - 2.2, zb, mx + 6, cy + 2.2, zb + 1.1), BLACK)]
        else:
            b += [("PCM5102A", bx(mx - 3.3, cy - 2.2, zb, mx + 3.3, cy + 2.2, zb + 1.1), BLACK), ("Elkos", rod((mx - 8, cy + 6, zb), "z", 4, 5) + rod((mx - 8, cy - 6, zb), "z", 4, 5), STEEL),
                  ("Klinkenbuchse am Modul (unbenutzt)", bx(mx + 2, cy - 11.8, zb, mx + 14, cy - 5.8, zb + 5), BLACK)]
        out.append(part(f"{ref} {name}", *place(fp_loc(ref), b)))
    for ref in ("JP1", "JP3"):                                # gesteckte Jumper
        a, c = Vector(*pad(ref, 1)), Vector(*pad(ref, 2))
        m = (a + c) / 2
        d = c - a
        s = Box(2.4 + abs(d.X), 2.4 + abs(d.Y), 6, align=MIN)
        out.append(part(f"Jumper {ref}", ("Kappe", Pos(m.X, m.Y, ZT + 2.7) * s, "#c8372d")))
    return group("Fertigmodule", out)


# ---------------------------------------------------------------- Einbauteile in Front, Deckel, Rueckwand, Boden
YP = -YI - G.SPK_POCKET[1]         # Grund der Lautsprechertasche
PN_Z = ZI - 10                     # Oberseite PN5180-Platine
PN_PINS = ["5V", "3V3", "RST", "NSS", "MOSI", "MISO", "BUSY", "GND", "SCK", "REQ", "IRQ", "GPIO", "AUX"]   # am Modul pruefen
SD_PINS = ["3V", "GND", "CLK", "D0", "CMD", "D3", "D1", "D2", "DET"]                                     # Adafruit #4682


def pn_pin(name):
    return (G.SPOT[0] + (PN_PINS.index(name) - 6) * 2.54, G.SPOT[1] - G.PN5180[1] / 2 + 2.0, PN_Z - 1.6)


def sd_pin(name):
    return (G.SD[0] + (SD_PINS.index(name) - 4) * 2.54, D / 2 - 3 - 22.9 + 1.6, G.SD_BOARD_TOP)


def usb_pin(i):
    return (G.USB[0] - 2.5 + 5 * i, D / 2 - 3 - 15 + 1.6, G.USB_BOARD_TOP)


def btn_lug(dx, side):
    return (dx + side * 6.0, G.BTN_Y, ZI - 31)


def ring_pt(deg, r, y):
    a = math.radians(deg)
    return (r * math.cos(a), y, G.SPK_Z + r * math.sin(a))


SPK_LUG = {"+": ring_pt(-14, 21.0, YP + 9.5), "-": ring_pt(-34, 21.0, YP + 9.5)}   # im Mittelloch der Halteplatte
SW_LUG = {1: (G.SWITCH[0] - 2.4, YI - 20, G.SWITCH[1]), 2: (G.SWITCH[0] + 2.4, YI - 20, G.SWITCH[1])}
JACK_Y = -YI + 11                   # hinteres Ende der Klinkenbuchse
JACK_LUG = {n: (G.JACK[0] + dx, JACK_Y + 4, G.JACK[1] + dz) for n, dx, dz in ((1, -3.5, 2.5), (2, 3.5, 2.5), (3, -3.5, -2.5), (4, 3.5, -2.5))}
EC_PIN = {n: (G.KNOB[0] + dx, G.KNOB[1] - 7.5, ZI + G.KNOB_POCKET[1] - 11) for n, dx in ((1, -2.5), (2, 0), (3, 2.5))}
FUSE = (-60.0, -50.0, 14.0, 38.0)   # x, y, z unten, z oben


def fittings():
    front, lid, back, floor = [], [], [], []
    zc = G.SPK_Z
    # Lautsprecher (Drehkoerper um die y-Achse)
    prof = Polygon((0, 0), (25, 0), (25, 3), (22, 3), (16, 18), (16, 28), (0, 28), align=None)
    basket = revolve(Plane.XY * prof, Axis.Y)
    basket -= Pos(0, -0.1, 0) * Rot(-90, 0, 0) * Cone(21, 8, 9, align=MIN)
    cone = Rot(-90, 0, 0) * (Cone(20.9, 7.9, 8.9, align=MIN) - Pos(0, 0, -0.5) * Cone(20.9, 7.9, 8.9, align=MIN))
    cap = Pos(0, 8.2, 0) * Rot(-90, 0, 0) * (Sphere(8) & Pos(0, 0, -8) * Cylinder(8, 5.0, align=MIN))
    L = Pos(0, YP, zc)
    lugs = Compound([bx(x - 2.6, y - 0.4, z - 1.2, x + 0.6, y + 0.4, z + 1.2) for x, y, z in SPK_LUG.values()])
    front.append(part("Lautsprecher 50 mm 4 Ohm", ("Korb und Magnet", L * basket, "#6b6f76"), ("Membran", L * cone, "#4a4a4e"),
                      ("Staubkappe", L * cap, "#8a8d92"), ("Loetfahnen", lugs, GOLD)))
    ring = rod((0, YP + 1.6, zc), "y", G.RING_OD, 1.6, G.RING_ID)
    led = []
    for i in range(24):
        a = i * 15 + 7.5
        loc = Pos(*ring_pt(a, G.RING_LED_R, YP + 0.8)) * Rot(0, -a, 0)
        led.append((loc * Box(5, 1.6, 5)).solids()[0])
    front.append(part("LED-Ring 24x WS2812B", ("Ringplatine", ring, PCB_BLACK), ("LEDs", Compound(led), "#ffd873")))
    front.append(part("Moosgummi-Ring", ("Ring", rod((0, YP + 3.2, zc), "y", G.FOAM[0], -YI - YP - 3.2, G.FOAM[1]), "#55585d")))
    hp = Pos(0, -YI + T / 2, zc) * Box(G.HP, T, G.HP) - rod((0, -YI - 1, zc), "y", G.HP_HOLE, T + 2)
    hp = hp.chamfer(G.HP_FASE, None, [e for e in hp.edges().filter_by(Axis.X) if e.center().Y > -YI + T - 0.01 and e.center().Z < zc])
    front.append(part("Halteplatte 72x72", ("Platte", hp, BIRCH2)))
    front += [part("Schraube 3x16", ("Schraube", screw((sx * G.HP_SCREW, -YI + T + 0.05, zc + sz * G.HP_SCREW), (0, -1, 0), 3, 14.9, 6), STEEL)) for sx in (-1, 1) for sz in (-1, 1)]
    jx, jz = G.JACK
    nut = Pos(jx, -D / 2, jz) * Rot(90, 0, 0) * extrude(RegularPolygon(4.6, 6), 2.2)
    front.append(part("Klinkenbuchse 3,5 mm", ("Gewinde M6", rod((jx, -D / 2 - 2.5, jz), "y", 6, 6.5 + 0.0, 3.6), STEEL), ("Mutter", nut - rod((jx, -D / 2 - 3, jz), "y", 6, 4), STEEL),
                      ("Koerper", rod((jx, -YI - 5, jz), "y", 11, 16), BLACK), ("Loetfahnen", Compound([bx(x - 0.8, JACK_Y, z - 0.2, x + 0.8, JACK_Y + 4.5, z + 0.2) for x, _, z in JACK_LUG.values()]), GOLD)))
    # Deckel
    for dx, name, col in ((-G.BTN_DX, "Zurueck", "#f2b705"), (0.0, "Play", "#2e9e5b"), (G.BTN_DX, "Vor", "#2f7fd6")):
        by = G.BTN_Y
        collar = fillet(Cylinder(15, 2.5, align=MIN).edges().group_by(Axis.Z)[-1], 1.2) - Cylinder(11.3, 3, align=MIN)
        plunger = fillet((Pos(0, 0, 0.5) * Cylinder(11, 5.5, align=MIN)).edges().group_by(Axis.Z)[-1], 1.5)
        body = rod((dx, by, ZI - 9), "z", 23.6, H - ZI + 9)
        nut = Pos(dx, by, ZI - 2) * (extrude(RegularPolygon(16.4, 8), 5) - Cylinder(11.9, 5, align=MIN))
        lug = Compound([bx(p[0] - 1.4, by - 0.3, ZI - 31, p[0] + 1.4, by + 0.3, ZI - 25) for p in (btn_lug(dx, -1), btn_lug(dx, 1))])
        lid.append(part(f"Arcade-Taster 24 mm {name}", ("Kragen", Pos(dx, by, H) * collar, WHITE), ("Druckkappe", Pos(dx, by, H) * plunger, col),
                        ("Gewindekoerper", body, "#e4e4e4"), ("Mutter", nut, "#c4c7cb"), ("Mikroschalter", bx(dx - 10, by - 5, ZI - 25, dx + 10, by + 5, ZI - 9), BLACK), ("Loetfahnen", lug, GOLD)))
    kx, ky = G.KNOB
    zb = ZI + G.KNOB_POCKET[1]
    knob = fillet(Cylinder(15, 15, align=MIN).edges().group_by(Axis.Z)[-1], 2.5) - Cylinder(3, 11, align=MIN)
    lid.append(part("Drehgeber EC11", ("Koerper", bx(kx - 6, ky - 6.5, zb - 7, kx + 6, ky + 6.5, zb), STEEL), ("Gewinde M7", rod((kx, ky, zb), "z", 6.9, H - zb + 2.2), BRASS),
                    ("Mutter", Pos(kx, ky, H) * (extrude(RegularPolygon(5.6, 6), 2) - Cylinder(3.45, 2, align=MIN)), STEEL), ("Achse", rod((kx, ky, H + 2.2), "z", 6, 10.5), STEEL),
                    ("Anschluesse", Compound([bx(p[0] - 0.4, p[1] - 0.2, p[2], p[0] + 0.4, p[1] + 0.2, zb - 5.5) + bx(p[0] - 0.4, p[1] - 0.2, zb - 6, p[0] + 0.4, ky - 6.5, zb - 5.5) for p in EC_PIN.values()]), GOLD)))
    lid.append(part("Drehknopf 30 mm", ("Knopf", Pos(kx, ky, H + 2.5) * knob, "#7a5638"), ("Zeiger", bx(kx - 0.7, ky + 4, H + 17.5, kx + 0.7, ky + 12, H + 17.7), WHITE)))
    sx0, sy0 = G.SPOT
    pw, ph = G.PN5180
    loops = []
    for i in range(4):                                        # Antennenschleifen des Lesers
        a, b2 = pw - 14 - i * 2.4, ph - 14 - i * 2.4
        loops += (extrude(RectangleRounded(a, b2, 3) - RectangleRounded(a - 1.2, b2 - 1.2, 2.4), 0.05)).solids()
    hdr = bx(sx0 - 16.5, sy0 - ph / 2 + 0.75, PN_Z - 4.1, sx0 + 16.5, sy0 - ph / 2 + 3.25, PN_Z - 1.6)
    lid.append(part("RFID-Leser PN5180", ("Leiterplatte", bx(sx0 - pw / 2, sy0 - ph / 2, PN_Z - 1.6, sx0 + pw / 2, sy0 + ph / 2, PN_Z), PCB_BLUE),
                    ("Antenne", Pos(sx0, sy0, PN_Z) * Compound(loops), GOLD), ("PN5180-Chip", bx(sx0 - 3, sy0 - 17, PN_Z - 2.5, sx0 + 3, sy0 - 11, PN_Z - 1.6), BLACK), ("Stiftleiste 13-pol.", hdr, BLACK)))
    for a in (-1, 1):
        for c in (-1, 1):
            x, y = sx0 + a * (pw / 2 - 4), sy0 + c * (ph / 2 - 4)
            lid.append(part("Distanzhuelse 10 mm", ("Huelse", rod((x, y, PN_Z), "z", 5, 10, 2.8), WHITE)))
            lid.append(part("Schraube 2,5x18", ("Schraube", screw((x, y, PN_Z - 1.6), (0, 0, 1), 2.5, 17.5, 4.6, csk=False), STEEL)))
    # Rueckwand
    yb = D / 2 - 3
    for name, top, px in (("Konsole USB-C", G.USB_BOARD_TOP, G.USB[0]), ("Konsole microSD", G.SD_BOARD_TOP, G.SD[0])):
        back.append(part(name, ("Klotz", bx(px - 13, YI - 14, top - 1.6 - T, px + 13, YI, top - 1.6), BIRCH2)))
    ux, uz = G.USB[0], G.USB_BOARD_TOP
    sock = fillet((Pos(ux, yb - 3.7, uz + 1.6) * Box(8.94, 7.4, 3.2)).edges().filter_by(Axis.Y), 1.4)
    sock -= fillet((Pos(ux, yb - 3, uz + 1.6) * Box(8.3, 6.8, 2.5)).edges().filter_by(Axis.Y), 1.1)
    back.append(part("USB-C-Breakout", ("Leiterplatte", bx(ux - 7, yb - 15, uz - 1.6, ux + 7, yb, uz), PCB_BLUE), ("USB-C-Buchse", sock, STEEL),
                     ("Zunge", Pos(ux, yb - 3.5, uz + 1.6) * Box(6.6, 5, 0.7), BLACK), ("Loetpads", Compound([rod((usb_pin(i)[0], usb_pin(i)[1], uz), "z", 2, 0.05) for i in (0, 1)]), GOLD),
                     ("CC-Widerstaende 5,1k", bx(ux - 2.4, yb - 10, uz, ux - 0.8, yb - 9.2, uz + 0.5) + bx(ux + 0.8, yb - 10, uz, ux + 2.4, yb - 9.2, uz + 0.5), BLACK)))
    sx, sz = G.SD[0], G.SD_BOARD_TOP
    slot = bx(sx - 7, yb - 14.5, sz, sx + 7, yb, sz + 1.8) - bx(sx - 5.7, yb - 13.5, sz + 0.4, sx + 5.7, yb + 1, sz + 1.4)
    back.append(part("microSD-Breakout Adafruit 4682", ("Leiterplatte", bx(sx - 12.7, yb - 22.9, sz - 1.6, sx + 12.7, yb, sz), PCB_BLUE), ("Kartenhalter", slot, STEEL),
                     ("Loetpads", Compound([rod((sd_pin(n)[0], sd_pin(n)[1], sz), "z", 1.8, 0.05) for n in SD_PINS]), GOLD)))
    back.append(part("microSD-Karte", ("Karte", bx(sx - 5.5, yb - 13, sz + 0.5, sx + 5.5, yb + 2, sz + 1.3), BLACK)))
    wx, wz = G.SWITCH
    lever = Pos(wx, D / 2 + 3, wz) * Rot(-90, 0, 0) * Rot(12, 0, 0) * (Cone(1.6, 2.6, 10, align=MIN) + Pos(0, 0, 10) * Sphere(2.6))
    back.append(part("Kippschalter Ein/Aus", ("Koerper", bx(wx - 6.5, YI - 11, wz - 4, wx + 6.5, YI + 1.5, wz + 4), "#3c6fb0"), ("Gewinde M6", rod((wx, YI + 1.5, wz), "y", 6, D / 2 + 3 - YI - 1.5), STEEL),
                     ("Mutter", Pos(wx, D / 2 + 2.2, wz) * Rot(90, 0, 0) * (extrude(RegularPolygon(4.9, 6), 2.2) - Cylinder(3, 3, align=MIN)), STEEL), ("Hebel", lever, "#d6dade"),
                     ("Loetfahnen", Compound([bx(x - 0.4, YI - 21, z - 1.2, x + 0.4, YI - 11, z + 1.2) for x, _, z in SW_LUG.values()]), GOLD)))
    # Boden: Halter mit Wanne, Zelle, Sicherung, Kabelbinder
    cx, cy, zc2 = -10.0, -59.0, T + 15.0
    tray = bx(cx - 40, cy - 15, T, cx + 40, cy + 15, T + 22) - bx(cx - 35, cy - 13.4, T + 15, cx + 35, cy + 13.4, T + 30) - rod((cx - 35, cy, zc2), "x", 26.8, 70)
    floor.append(part("Akkuhalter 26650", ("Halter", tray, BLACK), ("Federkontakte", bx(cx - 35, cy - 5, zc2 - 5, cx - 34.6, cy + 5, zc2 + 5) + bx(cx + 32.7, cy - 5, zc2 - 5, cx + 35, cy + 5, zc2 + 5), STEEL)))
    cell = fillet(rod((cx - 32.5, cy, zc2), "x", 26, 65).edges(), 1.0)
    floor.append(part("LiFePO4-Zelle 26650 3,2 V", ("Zelle", cell, "#2f9fb0"), ("Pluspol", rod((cx - 32.5, cy, zc2), "x", 9, -2), STEEL)))
    ty0, ty1, z0, z1 = cy - 15.05, cy + 15.05, T, zc2 + 13.1
    def loop(o):                                              # Band um Halter und Zelle, o = Abstand
        pts = [(ty0 - o, z0), (ty1 + o, z0), (ty1 + o, T + 22.4 + o / 2), (cy + 7 + o / 2, z1 + o), (cy - 7 - o / 2, z1 + o), (ty0 - o, T + 22.4 + o / 2)]
        return Polygon(*pts, align=None)
    band = Plane.YZ * (loop(0.6) - loop(0))
    floor.append(part("Kabelbinder am Akkuhalter", ("Band", Pos(cx - 30.5, 0, 0) * extrude(band, 2.5), "#e9e9e9")))
    fx, fy, f0, f1 = FUSE
    floor.append(part("Sicherungshalter mit Sicherung 3 A", ("Gehaeuse", rod((fx, fy, f0), "z", 8, f1 - f0), "#c8372d"), ("Ring", rod((fx, fy, (f0 + f1) / 2 - 1.5), "z", 9, 3), BLACK)))
    figur = [part("Beispielfigur", ("Fuss mit NFC-Tag", Pos(sx0, sy0, H - 2) * fillet(Cylinder(22.5, 6, align=MIN).edges().group_by(Axis.Z)[-1], 2), "#e26d5a"),
                  ("Koerper", Pos(sx0, sy0, H + 4) * fillet(Cone(16, 9, 30, align=MIN).edges().group_by(Axis.Z)[-1], 3), "#f0a04b"),
                  ("Kopf", Pos(sx0, sy0, H + 45) * Sphere(15), "#f5d0a9"), ("Ohren", Pos(sx0 - 10.5, sy0, H + 57) * Sphere(5.5) + Pos(sx0 + 10.5, sy0, H + 57) * Sphere(5.5), "#f0a04b"),
                  ("Augen und Nase", Pos(sx0 - 5, sy0 - 13.7, H + 48) * Sphere(1.9) + Pos(sx0 + 5, sy0 - 13.7, H + 48) * Sphere(1.9) + Pos(sx0, sy0 - 15, H + 43.5) * Sphere(2.4), BLACK))]
    return [group("Front", front), group("Deckel", lid), group("Rueckwand-Einbau", back), group("Akku", floor), group("Figur", figur)]


# ---------------------------------------------------------------- Kabel
RED, BLK, ORG, YEL, GRN, BLU, VIO, GRY, WHT, BRN, PNK = ("#d62f2f", "#4a4a4e", "#ef7f1a", "#f0cf2a", "#36a852", "#2f6fd6", "#8a4bc2", "#9a9ea5",
                                                         "#f4f4f2", "#8b5a35", "#ef86b0")
D_PWR, D_SIG, D_RIB, D_JMP = 1.9, 1.4, 1.1, 0.8              # Aussendurchmesser: Leistung, Signal, Flachband, Modulbruecken

XH_TOP = ZT + 9.8                                              # Oberkante eingesteckter XH-Stecker


def xh_plug(ref, n):
    """JST-XH-Buchsengehaeuse, steckt im Stiftsockel (nur der Teil ueber dem Sockel)."""
    w = (n - 1) * 2.5 + 3.6
    return part(f"Stecker {ref} JST-XH {n}-pol.", ("Gehaeuse", fp_loc(ref) * bx(-1.8, -2.6, 7.05, w - 1.8, 1.6, 9.8), "#faf8f1"))


def up(p, dz=6.0):
    return (p[0], p[1], p[2] + dz)


def wire_table():
    """(Gruppe, Name, Farbe, Ø, Wegpunkte). Erster/letzter Punkt = Anschluss."""
    w = []

    def add(grp, name, col, dia, *pts):
        w.append((grp, name, col, dia, pts))

    # J1 Akku: Halter -> Sicherung -> J1 (links an der Wand entlang), Minus vor der Platine
    p1, p2 = pad("J1", 1, XH_TOP), pad("J1", 2, XH_TOP)
    fx, fy, f0, f1 = FUSE
    add("Akku J1", "Plus Halter -> Sicherung (BAT_P)", RED, D_PWR, (-50, -56, 22), (-54, -53, 16), (-59, -49.8, 10.2), (fx, fy, f0))
    add("Akku J1", "J1.1 BAT_P Sicherung -> Stecker", RED, D_PWR, (fx, fy, f1), (-63, -47, 44), (-70.5, -36, 45), (-71.5, -10, 40), (-71.5, 20, 38), (-70, 48, 41), (p1[0] - 3, p1[1] + 1, 42.5), p1)
    add("Akku J1", "J1.2 BAT_N Minus -> Stecker", BLK, D_PWR, (30, -56, 22), (33.5, -52, 20), (31, -41.6, 13), (10, -41.3, 12), (-30, -41.3, 12), (-50, -41.8, 14), (-64, -40.8, 24),
        (-72.3, -32, 36), (-73.4, -10, 37), (-73.4, 20, 35.5), (-71.5, 45, 35.5), (-66, 50, 38.3), (p2[0] - 1, p2[1] - 3.2, 38.5), p2)
    # J2 Schalter (Dupont-Buchsen)
    for i, col, net in ((1, RED, "VBAT_IN"), (2, ORG, "VSYS")):
        p = pad("J2", i, ZT + 16.6)
        q = SW_LUG[i]
        dx = -1 if i == 1 else 1
        add("Schalter J2", f"J2.{i} {net}", col, D_PWR, p, (p[0] + dx, p[1] - 1, 48), (q[0] + dx * 1.8, 50, 72), (q[0] + dx * 1.2, 47.5, 92), (q[0], q[1] - 4, 99.6), q)
    # J3 Flachband zum PN5180: Pressstecker auf dem Wannenstecker, Adern am Leser einzeln
    xc = (pad("J3", 1)[0] + pad("J3", 9)[0]) / 2
    far = {1: "5V", 2: "GND", 3: "3V3", 5: "SCK", 6: "MOSI", 7: "MISO", 8: "NSS", 9: "BUSY", 10: "RST"}
    cols = [BRN, RED, ORG, YEL, GRN, BLU, VIO, GRY, WHT, BLK]
    net_of = {str(p): net for net, nodes in N.NETS.items() for r, p in nodes if r == "J3"}
    y0 = pad("J3", 1)[1] - 4.2
    order = sorted(far, key=lambda k: PN_PINS.index(far[k]))
    for k in range(1, 11):
        x = xc + (k - 5.5) * 1.27
        base = [(x, y0 + 0.6, 34.0), (x, y0 - 2.6, 36.5), (x, y0 - 3.2, 48), (x, y0 - 1.5, 70), (x, y0 + 4, 86)]
        if k in far:
            q = pn_pin(far[k])
            z = 91.5 + order.index(k) * 1.75                   # jede Ader faechert auf eigener Hoehe
            add("RFID J3 Flachband", f"J3.{k} {net_of[str(k)]} -> PN5180 {far[k]}", cols[k - 1], D_RIB, *base,
                (x, -30.5, z - 1.5), ((x + q[0]) / 2, -23, z), (q[0], -15.5, z + 1.2), (q[0], q[1], 111.5), (q[0], q[1], q[2] - 2.6))
        else:
            add("RFID J3 Flachband", "J3.4 GND (Ader offen)", cols[k - 1], D_RIB, *base, (x, -30.5, 91))
    # J4 microSD: rechts hinten, unter dem Breakout hoch
    far = {1: ("3V", RED), 2: ("GND", BLK), 3: ("CLK", YEL), 4: ("CMD", GRN), 5: ("D0", BLU)}
    slot = {1: 0, 2: 1, 3: 2, 5: 3, 4: 4}
    for i, (name, col) in far.items():
        p, q = pad("J4", i, XH_TOP), sd_pin(name)
        s = slot[i]
        lift = 2.6 if i == 5 else 0                            # D0 kreuzt CMD (Reihenfolge am Breakout anders)
        add("microSD J4", f"J4.{i} -> SD {name}", col, D_SIG, p, up((p[0] + 0.3, p[1], p[2]), 6 + (4 - s) * 0.4), (p[0] + (q[0] - p[0]) * 0.35, -22, 43 + lift), (q[0] * 0.55 + 21 + s * 0.5, 8, 44 + lift),
            (q[0], 40, 50), (q[0], q[1] - 6, 58), (q[0], q[1] - 0.6, 59.5), q)
    # J5 LED-Ring: Pads hinten am Ring, zwischen Moosgummi und Korb durch das Mittelloch der Halteplatte
    for i, col, deg, net in ((1, RED, 38, "+5V_SW"), (2, GRN, 28, "LED_DIN"), (3, BLK, 18, "GND")):
        p = pad("J5", i, XH_TOP)
        a, b, c, c2, d2 = (ring_pt(deg, rr, yy) for rr, yy in ((28, YP + 3.3), (25, YP + 3.65), (22.3, YP + 4.4), (21.7, -72.5), (21.2, -66)))
        o = (2 - i) * 1.9
        add("LED-Ring J5", f"J5.{i} {net}", col, 1.2, p, up(p, 8), (67 + o * 0.25, 12, 46 + o), (66, -20, 52 + o), (52, -48, 68 + o), (30, -59.5, d2[2] + o * 0.3), d2, c2, c, b, a)
    # J6 Taster: Signale einzeln, Masse von Taster zu Taster
    P = {i: pad("J6", i, XH_TOP) for i in (1, 2, 3, 4)}
    bz = -G.BTN_DX
    trunk = lambda p, s: [up(p, 8), (p[0] - 1, -37.5, 60), (p[0] - 1 + s * 0.2, -40, 82)]
    q = btn_lug(0, -1)
    add("Tasten J6", "J6.1 BTN_PLAY", GRN, D_SIG, P[1], *trunk(P[1], 0), (-13, -46, 93), (q[0], q[1], 96.5), q)
    q = btn_lug(-bz, -1)
    add("Tasten J6", "J6.2 BTN_NEXT (Vor)", BLU, D_SIG, P[2], *trunk(P[2], 0), (-9, -46.5, 89.5), (10, -48.3, 89.5), (30, -50, 91), (q[0] - 0.5, q[1], 95), q)
    q = btn_lug(bz, 1)
    add("Tasten J6", "J6.3 BTN_PREV (Zurueck)", YEL, D_SIG, P[3], up(P[3], 8), (P[3][0] - 1, -34.5, 58), (-21, -37, 80), (-31, -47, 92), (q[0], q[1], 95.5), q)
    q = btn_lug(bz, -1)
    add("Tasten J6", "J6.4 GND -> Zurueck", BLK, D_SIG, P[4], up(P[4], 8), (P[4][0] - 1, -31, 58), (-24, -33, 82), (-42, -43, 91), (q[0] + 1, q[1] + 1.5, 95), (q[0] + 0.7, q[1], q[2]))
    a, b = btn_lug(bz, -1), btn_lug(0, 1)
    add("Tasten J6", "GND Zurueck -> Play", BLK, D_SIG, (a[0] - 0.7, a[1], a[2]), (a[0], a[1] - 4, 95), (-38, -58.5, 90), (-10, -58.5, 91), (4.5, -56, 94), b)
    a, b = btn_lug(0, 1), btn_lug(-bz, 1)
    add("Tasten J6", "GND Play -> Vor", BLK, D_SIG, (a[0] + 1.4, a[1], a[2]), (a[0] + 4, a[1] - 2, 96), (22, -58, 92), (46, -57, 92), (b[0], b[1] - 1, 95), b)
    # J7 Drehgeber: hinter dem Flachband durch, rechts am Leser vorbei
    for i, col, net in ((1, VIO, "ENC_A"), (2, BLK, "GND"), (3, WHT, "ENC_B")):
        p, q = pad("J7", i, XH_TOP), EC_PIN[i]
        o = (i - 2) * 1.8
        add("Drehgeber J7", f"J7.{i} {net}", col, D_SIG, p, up(p, 9), (4 + o * 0.6, -28.5 - o * 0.5, 52 + o * 1.3), (30, -27, 64 + o), (52 + o * 0.3, -14, 70 + o), (56 + o, 15, 86), (q[0] + o * 0.4, 38, 108), (q[0], q[1] - 0.4, q[2] - 5), q)
    # J8 Klinke
    for i, col, net in ((1, WHT, "HP_L"), (2, RED, "HP_R"), (3, BLK, "GND"), (4, GRN, "HP_DET")):
        p, q = pad("J8", i, XH_TOP), JACK_LUG[i]
        add("Klinke J8", f"J8.{i} {net}", col, 1.2, p, up((p[0] + 0.6, p[1] - 0.4, p[2]), 6), ((p[0] + q[0]) / 2 + 1.5, -42, 39 + (4 if i < 3 else 0)), (q[0], q[1] + 7, q[2] + 0.4), q)
    # J9 USB-C: an der Rueckwand entlang
    for i, col, net in ((1, RED, "USB_5V"), (2, BLK, "GND")):
        p, q = pad("J9", i, XH_TOP), usb_pin(i - 1)
        o = (i - 1) * 2.2
        add("USB-C J9", f"J9.{i} {net}", col, D_PWR, p, up(p, 6 - o * 0.3), (-36 + o, 67.5, 40.5 - o), (-20, 70.5, 41 - o), (15, 70.5, 40.5 - o), (32, 68.6 - o * 1.1, 39.8 - o * 0.6), (q[0] - 4, 66 - o * 1.1, 35 - o * 0.6), (q[0], q[1] - 0.8, 28), q)
    # Lautsprecher: Klemme U4 -> Loetfahnen
    tx, ty = bw(51.65, 37.0)
    for s, k, col in ((-1.75, "+", RED), (1.75, "-", BLK)):
        q = SPK_LUG[k]
        o = 0 if k == "+" else 1.9
        add("Lautsprecher U4", f"Lautsprecher {k}", col, D_SIG, (tx + s, ty + 0.2, ZM + 4.6), (tx + s, ty + 5.5, ZM + 5.2), (tx + s * 1.1 + 0.5, ty + 7, 46), (22.5 + o, 10, 54), (26 + o, -20, 57.5), (27 + o, -46, q[2] + 1), (q[0] + 1.5, -60, q[2]), (q[0], -66, q[2]), q)
    # kurze Bruecken von den Modulen zu ihren Loetpads
    net_col = {"USB_5V": RED, "VBAT_IN": RED, "BAT_P": RED, "+5V_SW": RED, "GND": BLK, "BAT_N": BLK, "I2S_BCLK": YEL, "I2S_LRCK": GRN, "I2S_DOUT": BLU, "DAC_L": WHT, "DAC_R": ORG}
    for ref, key in (("U7", "Modul_TP5000"), ("U8", "Modul_Schutz_1S"), ("U9", "Modul_PCM5102")):
        nl = len(N.PAD_MODULES[key][2])
        names = N.PAD_MODULES[key][2] + N.PAD_MODULES[key][3]
        for i, nm in enumerate(names):
            net = next(k for k, v in N.NETS.items() if (ref, str(i + 1)) in v)
            a = pad(ref, i + 1)
            s = 1 if i < nl else -1
            add("Modulbruecken", f"{ref} {nm} ({net})", net_col[net], D_JMP, (a[0], a[1], ZT + 0.05), (a[0] + s * 0.2, a[1], ZT + 3.6), (a[0] + s * 2.2, a[1], ZT + 4.3), (a[0] + s * 3.4, a[1], ZT + 2.75))
    return w


def path_of(pts):
    return Edge.make_spline([Vector(*p) for p in pts])


def cables():
    groups, edges = {}, []
    for grp, name, col, dia, pts in wire_table():
        e = path_of(pts)
        edges.append((grp, name, dia, e))
        prof = Plane(origin=e @ 0, z_dir=e % 0) * Circle(dia / 2)
        groups.setdefault(grp, []).append(part(name, ("Litze", sweep(prof, path=e), col)))
    plugs = {"Akku J1": xh_plug("J1", 2), "microSD J4": xh_plug("J4", 5), "LED-Ring J5": xh_plug("J5", 3), "Tasten J6": xh_plug("J6", 4), "Drehgeber J7": xh_plug("J7", 3),
             "Klinke J8": xh_plug("J8", 4), "USB-C J9": xh_plug("J9", 2)}
    for g, p in plugs.items():
        groups[g].insert(0, p)
    dup = Compound([(Pos(*pad("J2", i, ZT + 2.6)) * Box(2.5, 2.5, 14, align=MIN)).solids()[0] for i in (1, 2)])
    groups["Schalter J2"].insert(0, part("Dupont-Buchsen J2", ("Gehaeuse", dup, BLACK)))
    m = (Vector(*pad("J3", 1)) + Vector(*pad("J3", 10))) / 2
    idc = bx(m.X - 8.6, m.Y - 3.0, ZT + 9.2, m.X + 8.6, m.Y + 3.0, ZT + 12.6) + bx(m.X - 8.6, m.Y - 3.0, ZT + 13.9, m.X + 8.6, m.Y + 3.0, ZT + 16.4)
    groups["RFID J3 Flachband"].insert(0, part("IDC-Pressstecker J3 2x5", ("Gehaeuse", idc, BLACK)))
    return group("Kabel", [group(f"Kabel {g}", ps) for g, ps in groups.items()]), edges


# ---------------------------------------------------------------- Pruefung
def walk(n, trail=()):
    if n.children:
        for c in n.children:
            yield from walk(c, trail + (n.label,))
    else:
        yield trail + (n.label,), n


def check(root, edges):
    bodies = [(t, s, s.bounding_box()) for t, s in walk(root) if "Kabel" not in t and t[-1] != "Moosgummi-Ring"]   # Moosgummi gibt nach
    bad = 0
    for grp, name, dia, e in edges:
        r, L = dia / 2, e.length
        n = max(8, int(L / 1.0))
        pts = [e @ (i / n) for i in range(n + 1)]
        # an beiden Enden ist Beruehrung gewollt
        pts = [p for i, p in enumerate(pts) if 2.5 < i * L / n < L - 2.5]
        bb = e.bounding_box()
        for t, s, b in bodies:
            if (b.min.X > bb.max.X + r or b.max.X < bb.min.X - r or b.min.Y > bb.max.Y + r or b.max.Y < bb.min.Y - r or b.min.Z > bb.max.Z + r or b.max.Z < bb.min.Z - r):
                continue
            near = [p for p in pts if b.min.X - r < p.X < b.max.X + r and b.min.Y - r < p.Y < b.max.Y + r and b.min.Z - r < p.Z < b.max.Z + r]
            worst = None
            for p in near:
                d = min(0.0 if q.is_inside(p) else q.distance_to(p) for q in s.solids())
                if d < r - 0.1 and (worst is None or d < worst[0]):
                    worst = (d, p)
            if worst:
                bad += 1
                print(f"  {grp} | {name}: {t[-1]} Abstand {worst[0] - r:.1f} bei {tuple(round(v, 1) for v in worst[1])}")
    samp = [(g, n, d, [e @ (i / 150) for i in range(151)]) for g, n, d, e in edges]
    for i, (g, n, d, a) in enumerate(samp):
        for g2, n2, d2, b in samp[i + 1:]:
            m = min(((p - q).length, p) for p in a for q in b if abs(p.X - q.X) < 2 and abs(p.Y - q.Y) < 2) if any(abs(p.X - q.X) < 2 and abs(p.Y - q.Y) < 2 for p in a[::5] for q in b[::5]) else None
            if m and m[0] < (d + d2) / 2 - 0.35:
                bad += 1
                print(f"  Litze/Litze: {n} x {n2}: Achsabstand {m[0]:.1f} (soll {(d + d2) / 2:.1f}) bei {tuple(round(v, 1) for v in m[1])}")
    print(f"Pruefung Kabel: {bad} Befunde")


def check_parts(root):
    """Echte Durchdringungen zwischen starren Bauteilen (> 0,5 mm3). Schrauben und Jumper stecken absichtlich."""
    skip = ("chraube", "Beschriftung", "Jumper", "Moosgummi")
    b = [(t[-1], t[-2], q, q.bounding_box()) for t, s in walk(root) if "Kabel" not in t and not any(k in t[-1] for k in skip) for q in s.solids()]
    bad = 0
    for (n1, g1, s1, b1), (n2, g2, s2, b2) in itertools.combinations(b, 2):
        if (g1 == g2 and ":" in n1) or any(getattr(b1.min, c) > getattr(b2.max, c) - 0.05 or getattr(b2.min, c) > getattr(b1.max, c) - 0.05 for c in "XYZ"):
            continue
        cut = s1 & s2
        v = sum(q.volume for q in cut.solids()) if cut is not None else 0
        if v > 0.5:
            bad += 1
            c = cut.solids()[0].bounding_box()
            print(f"  {n1} x {n2}: {v:.0f} mm3, x {c.min.X:.1f}..{c.max.X:.1f}, y {c.min.Y:.1f}..{c.max.Y:.1f}, z {c.min.Z:.1f}..{c.max.Z:.1f}")
    print(f"Pruefung Bauteile: {bad} Durchdringungen")


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    out = args[0] if args else os.path.join(HERE, "musikbox-komplett.step")
    cab, edges = cables()
    root = group("Musikbox", [enclosure(), carrier(), modules()] + fittings() + [cab])
    if "--check" in sys.argv:
        check(root, edges)
        check_parts(root)
    export_step(root, out)
    n = sum(1 for _ in walk(root))
    total = sum(e.length for g, _, _, e in edges if g != "Modulbruecken") / 1000
    print(f"{out}: {os.path.getsize(out) / 1e6:.1f} MB, {n} Koerper, {len(edges)} Litzen, {total:.1f} m Kabel")
    for g in dict.fromkeys(g for g, *_ in edges):
        ls = [e.length for gg, _, _, e in edges if gg == g]
        print(f"  {g}: {len(ls)} Litzen, laengste {max(ls):.0f} mm")


if __name__ == "__main__":
    main()

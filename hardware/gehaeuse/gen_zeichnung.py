#!/usr/bin/env python3
"""Fertigungszeichnungen fuer das Holzgehaeuse (A3 quer, normnah nach ISO 128 / ISO 129 / ISO 7200).

Alle Masse kommen aus gen_gehaeuse.py; hier wird nur gezeichnet. Erzeugt neben diesem Skript:
  zeichnungen/blatt-NN-*.svg        ein Blatt pro Datei, 420 x 297 mm, Massstab steht im Schriftfeld
  zeichnungen/fertigungszeichnung.html   alle Blaetter hintereinander: im Browser drucken -> A3 quer, 100 %, PDF

Nur Python-Standardbibliothek. Aufruf:  python gen_zeichnung.py
Fuer andere Ist-Dicke der Platten: T in gen_gehaeuse.py aendern, beide Skripte neu laufen lassen.
"""
import datetime
import math
import os

import gen_gehaeuse as G
from gen_gehaeuse import D, H, POST, SIDE_L, T, W, XI, YI, FALZ_B, FALZ_T, BODEN_LUFT

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "zeichnungen")
PW, PH = 420.0, 297.0
DATUM = datetime.date.today().strftime("%d.%m.%Y")
R_DECKEL = 6.0          # Kantenradius Deckel oben
R_KANTE = 2.0           # senkrechte Aussenkanten
FASE = 1.0              # Eckleiste
POST_L = G.Z_TOP_IN - T


def n(x, dec=2):
    s = f"{x:.{dec}f}".rstrip("0").rstrip(".")
    if s in ("-0", ""):
        s = "0"
    return s.replace(".", ",").replace("-", "−")


def esc(s):
    return str(s).replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


# ---------------------------------------------------------------- Blatt
STYLE = """
.k{stroke:#000;stroke-width:.5;fill:none;stroke-linejoin:round}
.t{stroke:#000;stroke-width:.25;fill:none}
.h{stroke:#000;stroke-width:.25;fill:none;stroke-dasharray:2 1}
.c{stroke:#000;stroke-width:.18;fill:none;stroke-dasharray:6 1.2 1 1.2}
.d{stroke:#000;stroke-width:.18;fill:none}
.r{stroke:#b03a2e;stroke-width:.25;fill:none;stroke-dasharray:1.2 .8}
.sec{stroke:#000;stroke-width:.5;stroke-linejoin:round}
text{font-family:Arial,Helvetica,sans-serif;fill:#000}
"""
DEFS = """<defs>
<pattern id="h45" width="2" height="2" patternUnits="userSpaceOnUse" patternTransform="rotate(45)">
<line x1="0" y1="0" x2="0" y2="2" stroke="#000" stroke-width=".18"/></pattern>
<pattern id="h135" width="2" height="2" patternUnits="userSpaceOnUse" patternTransform="rotate(135)">
<line x1="0" y1="0" x2="0" y2="2" stroke="#000" stroke-width=".18"/></pattern>
<pattern id="hx" width="1.6" height="1.6" patternUnits="userSpaceOnUse" patternTransform="rotate(45)">
<line x1="0" y1="0" x2="0" y2="1.6" stroke="#000" stroke-width=".15"/>
<line x1="0" y1="0" x2="1.6" y2="0" stroke="#000" stroke-width=".15"/></pattern>
</defs>"""


class Sheet:
    def __init__(self, nr, key, title, scale, part=""):
        self.nr, self.key, self.title, self.scale, self.part = nr, key, title, scale, part
        self.e = []

    # Grundelemente (Blattkoordinaten in mm, y nach unten)
    def add(self, s):
        self.e.append(s)

    def line(self, x1, y1, x2, y2, c="t"):
        self.add(f'<line x1="{x1:.3f}" y1="{y1:.3f}" x2="{x2:.3f}" y2="{y2:.3f}" class="{c}"/>')

    def poly(self, pts, c="k", fill=None, closed=True):
        tag = "polygon" if closed else "polyline"
        p = " ".join(f"{x:.3f},{y:.3f}" for x, y in pts)
        st = f' style="fill:{fill}"' if fill else ""
        self.add(f'<{tag} points="{p}" class="{c}"{st}/>')

    def rect(self, x, y, w, h, c="k", rx=0, fill=None):
        st = f' style="fill:{fill}"' if fill else ""
        r = f' rx="{rx:.3f}"' if rx else ""
        self.add(f'<rect x="{x:.3f}" y="{y:.3f}" width="{w:.3f}" height="{h:.3f}"{r} class="{c}"{st}/>')

    def circle(self, cx, cy, r, c="k", fill=None):
        st = f' style="fill:{fill}"' if fill else ""
        self.add(f'<circle cx="{cx:.3f}" cy="{cy:.3f}" r="{r:.3f}" class="{c}"{st}/>')

    def path(self, d, c="k", fill=None):
        st = f' style="fill:{fill}"' if fill else ""
        self.add(f'<path d="{d}" class="{c}"{st}/>')

    def text(self, x, y, s, size=3.0, anchor="start", bold=False, rot=0, color=None, italic=False):
        a = f' text-anchor="{anchor}"' if anchor != "start" else ""
        b = ' font-weight="bold"' if bold else ""
        i = ' font-style="italic"' if italic else ""
        col = f' style="fill:{color}"' if color else ""
        tr = f' transform="rotate({rot} {x:.3f} {y:.3f})"' if rot else ""
        self.add(f'<text x="{x:.3f}" y="{y:.3f}" font-size="{size}"{a}{b}{i}{col}{tr}>{esc(s)}</text>')

    def lines(self, x, y, rows, size=2.8, lh=None, **kw):
        lh = lh or size * 1.45
        for i, r in enumerate(rows):
            if r:
                bold = r.startswith("**")
                self.text(x, y + i * lh, r.strip("*"), size, bold=bold, **kw)
        return y + len(rows) * lh

    def arrow(self, x, y, dx, dy, L=2.5, w=0.55):
        l = math.hypot(dx, dy) or 1
        ux, uy = dx / l, dy / l
        bx, by = x - ux * L, y - uy * L
        self.poly([(x, y), (bx - uy * w, by + ux * w), (bx + uy * w, by - ux * w)], "d", fill="#000")

    def centermark(self, cx, cy, r):
        k = r + 1.5
        self.line(cx - k, cy, cx + k, cy, "c")
        self.line(cx, cy - k, cx, cy + k, "c")

    # Bemassung: Objektpunkte (x1, yo1), (x2, yo2), Masslinie bei yl
    def dim_h(self, x1, yo1, x2, yo2, yl, txt, size=2.8):
        if x1 > x2:
            x1, yo1, x2, yo2 = x2, yo2, x1, yo1
        for x, yo in ((x1, yo1), (x2, yo2)):
            sgn = 1 if yl > yo else -1
            self.line(x, yo + sgn * 0.8, x, yl + sgn * 1.5, "d")
        self.line(x1, yl, x2, yl, "d")
        if x2 - x1 >= 7:
            self.arrow(x1, yl, -1, 0)
            self.arrow(x2, yl, 1, 0)
            self.text((x1 + x2) / 2, yl - 0.8, txt, size, "middle")
        else:
            self.line(x1 - 4, yl, x2 + 4, yl, "d")
            self.arrow(x1, yl, 1, 0)
            self.arrow(x2, yl, -1, 0)
            self.text(x2 + 4.5, yl - 0.8, txt, size)

    def dim_v(self, y1, xo1, y2, xo2, xl, txt, size=2.8):
        if y1 > y2:
            y1, xo1, y2, xo2 = y2, xo2, y1, xo1
        for y, xo in ((y1, xo1), (y2, xo2)):
            sgn = 1 if xl > xo else -1
            self.line(xo + sgn * 0.8, y, xl + sgn * 1.5, y, "d")
        self.line(xl, y1, xl, y2, "d")
        if y2 - y1 >= 7:
            self.arrow(xl, y1, 0, -1)
            self.arrow(xl, y2, 0, 1)
            self.text(xl - 0.8, (y1 + y2) / 2, txt, size, "middle", rot=-90)
        else:
            self.line(xl, y1 - 4, xl, y2 + 4, "d")
            self.arrow(xl, y1, 0, 1)
            self.arrow(xl, y2, 0, -1)
            self.text(xl - 0.8, y1 - 4.5, txt, size, "start", rot=-90)

    def leader(self, x, y, tx, ty, txt, size=2.8, anchor="start"):
        self.arrow(x, y, x - tx, y - ty, 2.2, 0.5)
        ex = tx + (12 if anchor == "start" else -12) * 0
        self.line(x, y, tx, ty, "d")
        w = len(txt) * size * 0.52
        x2 = tx + w if anchor == "start" else tx - w
        self.line(tx, ty, x2, ty, "d")
        self.text(tx if anchor == "start" else x2, ty - 0.8, txt, size)

    def bubble(self, x, y, num, r=2.6):
        self.circle(x, y, r, "t", fill="#fff")
        self.text(x, y + 1.05, str(num), 2.9, "middle", bold=True)

    def datum(self, x, y, letter, dx, dy):
        """Bezugsdreieck (ISO 5459) an Kante bei (x, y), Fahne in Richtung (dx, dy)."""
        l = math.hypot(dx, dy)
        ux, uy = dx / l, dy / l
        w = 1.6
        self.poly([(x - uy * w, y + ux * w), (x + uy * w, y - ux * w), (x + ux * 2.4, y + uy * 2.4)], "d", fill="#000")
        bx, by = x + ux * 7, y + uy * 7
        self.line(x + ux * 2.4, y + uy * 2.4, bx, by, "d")
        self.rect(bx - 2.6 + ux * 2.6, by - 2.6 + uy * 2.6, 5.2, 5.2, "t", fill="#fff")
        self.text(bx + ux * 2.6, by + uy * 2.6 + 1.2, letter, 3.4, "middle", bold=True)

    def section_mark(self, x, y, letter, dx, dy):
        """Schnittverlauf-Ende: dicke Strichmarke + Blickpfeil (dx, dy) + Buchstabe."""
        self.line(x - (4 if dy else 0), y - (4 if dx else 0), x + (4 if dy else 0), y + (4 if dx else 0), "k")
        self.line(x, y, x + dx * 6, y + dy * 6, "t")
        self.arrow(x + dx * 6, y + dy * 6, dx, dy)
        self.text(x + dx * 9 + (2.5 if dy else 0), y + dy * 9 + 1.3 + (0 if dy else -2.5), letter, 4, "middle", bold=True)

    def table(self, x, y, widths, header, rows, size=2.5, rh=4.6, title=None, wrap=None):
        """Einfache Tabelle; rows: Listen von Zellen. Gibt Unterkante zurueck."""
        if title:
            self.text(x, y - 1.5, title, 3.2, bold=True)
        tw = sum(widths)
        allrows = [header] + rows
        yy = y
        for i, r in enumerate(allrows):
            self.rect(x, yy, tw, rh, "t", fill="#eee" if i == 0 else None)
            xx = x
            for j, (cw, cell) in enumerate(zip(widths, r)):
                if j:
                    self.line(xx, yy, xx, yy + rh, "t")
                num = j > 0 and isinstance(cell, str) and cell != "" and all(ch in "0123456789,−" for ch in cell)
                self.text(xx + (cw - 1 if num else 1), yy + rh - 1.35, cell, size,
                          "end" if num else "start", bold=(i == 0))
                xx += cw
            yy += rh
        return yy

    def frame(self, total):
        s = []
        s.append(f'<rect x="20" y="10" width="{PW - 30}" height="{PH - 20}" class="k" style="stroke-width:.7"/>')
        # Zentriermarken
        for x, y, x2, y2 in ((PW / 2, 10, PW / 2, 5), (PW / 2, PH - 10, PW / 2, PH - 5),
                             (20, PH / 2, 13, PH / 2), (PW - 10, PH / 2, PW - 5, PH / 2)):
            s.append(f'<line x1="{x}" y1="{y}" x2="{x2}" y2="{y2}" class="k"/>')
        # Schriftfeld 180 x 36 (ISO 7200-artig)
        x0, y0, w, h = PW - 10 - 180, PH - 10 - 36, 180, 36
        s.append(f'<rect x="{x0}" y="{y0}" width="{w}" height="{h}" class="k" style="fill:#fff"/>')
        cells = [  # x, y, w, h, Bezeichnung, Inhalt, Groesse
            (0, 0, 110, 12, "Benennung", self.title, 4.6),
            (110, 0, 70, 12, "Teil / Pos.", self.part or "–", 2.8),
            (0, 12, 50, 8, "Werkstoff", "Birke-Multiplex 9 mm" if self.key not in ("toleranz", "montage") else "siehe Stückliste", 2.8),
            (50, 12, 30, 8, "Massstab", self.scale, 3.2),
            (80, 12, 50, 8, "Allgemeintoleranz", "Blatt 7, Klasse «Holz fein»", 2.6),
            (130, 12, 50, 8, "Masse in", "mm", 3.2),
            (0, 20, 50, 8, "Projekt", "Einot Musikbox", 3.0),
            (50, 20, 40, 8, "Datum", DATUM, 3.0),
            (90, 20, 40, 8, "Gezeichnet", "Claude / gen_zeichnung.py", 2.4),
            (130, 20, 50, 8, "Zeichnungs-Nr.", f"EIN-GEH-{self.nr:02d}", 3.2),
            (0, 28, 130, 8, "Quelle", "hardware/gehaeuse/gen_gehaeuse.py – nicht von Hand ändern", 2.6),
            (130, 28, 50, 8, "Blatt", f"{self.nr} / {total}", 3.4),
        ]
        for cx, cy, cw, ch, lab, val, fs in cells:
            s.append(f'<rect x="{x0 + cx}" y="{y0 + cy}" width="{cw}" height="{ch}" class="t"/>')
            s.append(f'<text x="{x0 + cx + 1}" y="{y0 + cy + 2.4}" font-size="1.9" style="fill:#555">{esc(lab)}</text>')
            bold = ' font-weight="bold"' if lab == "Benennung" else ""
            s.append(f'<text x="{x0 + cx + 1.5}" y="{y0 + cy + ch - 1.6}" font-size="{fs}"{bold}>{esc(val)}</text>')
        # Projektionssymbol Methode 1 (europaeisch)
        px, py = x0 + 160, y0 + 5.6
        s.append(f'<g transform="translate({px} {py})"><polygon points="-9,-2.2 -3,-3.6 -3,3.6 -9,2.2" class="t"/>'
                 f'<circle cx="5" cy="0" r="3.6" class="t"/><circle cx="5" cy="0" r="1.5" class="t"/>'
                 f'<line x1="-11" y1="0" x2="10" y2="0" class="c"/></g>')
        return s

    def svg(self, total):
        body = "\n".join(self.frame(total) + self.e)
        return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{PW}mm" height="{PH}mm" viewBox="0 0 {PW} {PH}">\n'
                f'<style>{STYLE}</style>\n{DEFS}\n<rect width="100%" height="100%" fill="#fff"/>\n{body}\n</svg>\n')


def view(ox, oy, s=1.0):
    """Lokale Koordinaten (u nach rechts, v nach oben) -> Blatt."""
    return lambda u, v: (ox + u * s, oy - v * s)


def grain(sh, x, y, L=24, vertical=False, txt="Faserrichtung Deckfurnier"):
    if vertical:
        sh.line(x, y - L / 2, x, y + L / 2, "d")
        sh.arrow(x, y - L / 2, 0, -1, 2, 0.6)
        sh.arrow(x, y + L / 2, 0, 1, 2, 0.6)
        sh.text(x - 1.2, y, txt, 2.2, "middle", rot=-90, italic=True)
    else:
        sh.line(x - L / 2, y, x + L / 2, y, "d")
        sh.arrow(x - L / 2, y, -1, 0, 2, 0.6)
        sh.arrow(x + L / 2, y, 1, 0, 2, 0.6)
        sh.text(x, y - 1.2, txt, 2.2, "middle", italic=True)


# ---------------------------------------------------------------- Platten-Features
def short(label):
    s = label.split(" Ø")[0].split(", ")[0]
    s = s.replace(" (optional)", "").replace(" versenkt", "")
    return "Platinenbolzen M3" if s.startswith("M3 Senkkopf") else s


def feature_rows(p):
    """Bohrtabelle: eine Zeile pro Lage, Lochbilder (Gitter, LED) als je eine Zeile."""
    rows, marks = [], []
    feats = p.features
    grid = [f for f in feats if f["label"].startswith("Gitter")]
    leds = [f for f in feats if f["label"].startswith("LED")]
    through_at = {(f["u"], f["v"]) for f in feats if "pocket" not in f}
    for f in feats:
        if f in grid or f in leds:
            continue
        side = f.get("pocket", "durch")
        typ = f["type"]
        tol, tool = "Lage ±0,5", ""
        if typ == "falz":
            mass = f"{n(f['w'])} × {n(f['h'])}"
            x = 0 if f["edge"] == "links" else p.w - f["w"]
            X, Y = n(x), "0"
            tiefe = n(f["depth"])
            tool, tol = "Kreissäge/Falzfräser", "B +0,2/0 · T ±0,2"
            bez = f"Falz {f['edge']} (von aussen)"
            anchor = (f["u"], p.h * 0.62)
        else:
            X, Y = n(f["u"]), n(f["v"])
            anchor = (f["u"], f["v"])
            if typ == "circle":
                d = f["d"]
                mass = f"Ø{n(d)}"
                if "3,5x25" in f["label"]:
                    mass, tool = "Ø4 · Senkung 90° Ø7,5", "Holzbohrer + Senker"
                elif "M3" in f["label"]:
                    mass, tool = "Ø3,4 · Senkung 90° Ø6,5", "Holzbohrer + Senker"
                elif d >= 14:
                    tool = f"Forstner Ø{n(d)}"
                else:
                    tool = f"Holzbohrer Ø{n(d)}"
                tol += " · Ø +0,3/0" if side == "durch" else ""
                if f["label"].startswith("Mulde"):
                    tol = "Ø +1/0 · T ±0,3"
            else:
                mass = f"{n(f['w'])} × {n(f['h'])} R{n(f['r'])}"
                tool = "Oberfräse" if side != "durch" else "vorbohren + Feile"
                tol += " · +0,3/0" if side == "durch" else ""
            tiefe = "durch" if side == "durch" else n(f["depth"])
            if side != "durch" and not f["label"].startswith("Mulde"):
                tol = "T ±0,3" + (" · koax." if (f["u"], f["v"]) in through_at else " · Lage ±0,5")
            bez = short(f["label"])
        xin = n(p.w - (x if typ == "falz" else f["u"]) - (f["w"] if typ == "falz" else 0)) if side == "innen" else ""
        rows.append([bez, X, Y, xin, mass, tiefe, "aussen" if side == "durch" else side, tool, tol])
        conc = side != "durch" and (f["u"], f["v"]) in through_at
        marks.append((anchor, f, conc))
    if grid:
        g0 = grid[len(grid) // 2]
        cx, cv = W / 2, G.SPK_Z
        rows.append([f"Lochbild Gitter, {len(grid)} Bohrungen", n(cx), n(cv), "", "Ø4, Dreieckraster 6,5",
                     "durch", "aussen", "Holzbohrer Ø4", "Raster ±0,3"])
        marks.append(((cx + 3.25, cv + 0), {"type": "circle", "d": 4}, False))
    if leds:
        rows.append([f"Lochkreis LED, {len(leds)} Bohrungen", n(W / 2), n(G.SPK_Z), "",
                     f"Ø5, TK Ø{n(2 * G.RING_LED_R)}, 7,5°+n·15°", "durch", "aussen", "Holzbohrer Ø5",
                     "TK ±0,3"])
        f0 = leds[0]
        marks.append(((f0["u"], f0["v"]), f0, False))
    for i, r in enumerate(rows):
        r.insert(0, str(i + 1))
    return rows, marks


def draw_panel(sh, p, V, s=1.0, show_bubbles=True, hidden=True):
    x0, y1 = V(0, 0)
    x1, y0 = V(p.w, p.h)
    sh.rect(x0, y0, x1 - x0, y1 - y0, "k")
    for f in p.features:
        inner = f.get("pocket") == "innen"
        if inner and not hidden:
            continue
        c = "h" if inner else ("k" if "pocket" not in f else "k")
        if f["type"] == "falz":
            u0 = f["u"] - f["w"] / 2
            ax, ay = V(u0, p.h)
            sh.rect(ax, ay, f["w"] * s, p.h * s, "h")
            continue
        cx, cy = V(f["u"], f["v"])
        if f["type"] == "circle":
            sh.circle(cx, cy, f["d"] / 2 * s, c if f["d"] > 4.5 or inner else "t")
            if "pocket" not in f and f["d"] > 5:
                sh.centermark(cx, cy, f["d"] / 2 * s)
        else:
            w, h, r = f["w"] * s, f["h"] * s, f["r"] * s
            sh.rect(cx - w / 2, cy - h / 2, w, h, c, rx=r)
            if "pocket" not in f:
                sh.centermark(cx, cy, max(w, h) / 2)


def place_bubbles(sh, p, V, marks, s=1.0):
    for i, (anchor, f, conc) in enumerate(marks):
        cx, cy = V(*anchor)
        if f["type"] == "falz":
            bx = cx + (6 if f["edge"] == "links" else -6)
            sh.line(cx, cy, bx, cy, "d")
            sh.bubble(bx + (2.6 if f["edge"] == "links" else -2.6), cy, i + 1)
            continue
        r = (f.get("d") or max(f.get("w", 4), f.get("h", 4))) / 2 * s
        ang = math.radians(135 if conc else 45)
        ex, ey = cx + math.cos(ang) * r, cy - math.sin(ang) * r
        bx, by = cx + math.cos(ang) * (r + 5.5), cy - math.sin(ang) * (r + 5.5)
        sh.line(ex, ey, bx, by, "d")
        sh.bubble(bx + math.cos(ang) * 2.6, by - math.sin(ang) * 2.6, i + 1)


HOLE_W = [7, 40, 11, 11, 11, 29, 10, 11, 24, 28]
HOLE_H = ["Nr", "Bezeichnung", "X", "Y", "X innen", "Mass", "Tiefe", "Seite", "Werkzeug", "Toleranz"]


def hole_table(sh, p, x, y):
    rows, marks = feature_rows(p)
    yb = sh.table(x, y, HOLE_W, HOLE_H, rows, size=2.1, rh=4.4, title=f"Bearbeitungstabelle {p.name}")
    yb = sh.lines(x, yb + 4, [
        "X/Y: Mittelpunkt ab Bezugskanten A (unten) und B (links), Teil VON AUSSEN gesehen.",
        "«X innen»: dasselbe Mass von der Innenseite her gemessen (Teil umgedreht, Kante B rechts).",
        "«koax.»: Tasche mittig auf der Durchgangsbohrung. Erst die Durchgangsbohrung (oder Ø2-Pilot) von",
        "aussen bohren, dann von innen auf diesen Mittelpunkt ansenken – so liegen beide sicher übereinander.",
    ], 2.3)
    return rows, marks, yb


def wall_section(sh, p, x0, ys_out, s, letter, cut_v):
    """Schnitt durch eine Wand (Aufsicht von oben), Aussenseite unten."""
    def P(u, t):
        return (x0 + u * s, ys_out - t * s)
    fl = [f for f in p.features if f["type"] == "falz"]
    lw = next((f["w"] for f in fl if f["edge"] == "links"), 0)
    rw = next((f["w"] for f in fl if f["edge"] == "rechts"), 0)
    ft = fl[0]["depth"] if fl else 0
    pts = [P(0, 0), P(p.w, 0)]
    if rw:
        pts += [P(p.w, T - ft), P(p.w - rw, T - ft), P(p.w - rw, T)]
    else:
        pts += [P(p.w, T)]
    if lw:
        pts += [P(lw, T), P(lw, T - ft), P(0, T - ft)]
    else:
        pts += [P(0, T)]
    # Taschen/Bohrungen, die vom Schnitt getroffen werden
    sh.poly(pts, "sec", fill="url(#h45)")
    sh.text(x0 + p.w * s / 2, ys_out + 4, "aussen", 2.4, "middle", italic=True)
    sh.text(x0 + p.w * s / 2, ys_out - T * s - 1.5, "innen", 2.4, "middle", italic=True)
    sh.text(x0 - 2, ys_out - T * s / 2 + 1.5, f"{letter}–{letter}", 4, "end", bold=True)
    return P


# ---------------------------------------------------------------- Blaetter
def sheet_overview(panels, total):
    sh = Sheet(1, "zusammenbau", "Gehäuse Musikbox – Zusammenbau", "1:2", "Baugruppe, Pos. 1–18")
    s = 0.5
    # Vorderansicht
    ox, oy = 50.0, 128.0
    V = view(ox, oy, s)
    sh.text(ox, 22, "Vorderansicht", 3.5, bold=True)
    x0, y0 = V(0, H)
    x1, y1 = V(W, 0)
    rr = R_DECKEL * s
    sh.path(f"M{x0:.2f} {y1:.2f}V{y0 + rr:.2f}A{rr} {rr} 0 0 1 {x0 + rr:.2f} {y0:.2f}H{x1 - rr:.2f}"
            f"A{rr} {rr} 0 0 1 {x1:.2f} {y0 + rr:.2f}V{y1:.2f}Z", "k")
    xa, ya = V(0, H - T)
    sh.line(xa, ya, x1, ya, "t")
    front = panels["front"]
    for f in front.features:
        if f.get("pocket") or f["label"].startswith("Gitter"):
            continue
        cx, cy = V(f["u"], f["v"])
        sh.circle(cx, cy, f["d"] / 2 * s, "t")
    cx, cy = V(W / 2, G.SPK_Z)
    sh.circle(cx, cy, 22 * s, "t")
    sh.text(cx, cy + 1, "Gitter", 2.2, "middle")
    sh.centermark(cx, cy, 33 * s)
    for fx, fy in G.FEET:
        if fy < 0:
            u = fx + W / 2
            a, b = V(u - 7.5, 0)
            sh.rect(a, b, 15 * s, 4 * s, "t")
    sh.dim_h(x0, y0 + rr, x1, y0 + rr, y0 - 8, "170 ±0,3")
    sh.dim_v(y0, x0, y1, x0, x0 - 10, "140 ±0,5")
    sh.dim_v(y0, x1, ya, x1, x1 + 6, "9")
    sh.dim_v(ya, x1, y1, x1, x1 + 6, "131 ±0,2")
    sh.leader(x0 + rr * 0.3, y0 + rr * 0.3, x0 + 14, y0 - 3, f"R{n(R_DECKEL)} rundum", 2.5)
    sh.text(x0, y1 + 9, "+ 4 Gummifüsse Ø15 × 4", 2.4)
    # Seitenansicht von links (rechts von der Vorderansicht)
    ox2 = 175.0
    V2 = view(ox2, oy, s)
    sh.text(ox2, 22, "Seitenansicht von links", 3.5, bold=True)
    a0, b0 = V2(0, H)
    a1, b1 = V2(D, 0)
    sh.path(f"M{a0:.2f} {b1:.2f}V{b0 + rr:.2f}A{rr} {rr} 0 0 1 {a0 + rr:.2f} {b0:.2f}H{a1 - rr:.2f}"
            f"A{rr} {rr} 0 0 1 {a1:.2f} {b0 + rr:.2f}V{b1:.2f}Z", "k")
    _, yd = V2(0, H - T)
    sh.line(a0, yd, a1, yd, "t")
    rf = (T - FALZ_T) * s
    sh.line(a0 + rf, yd, a0 + rf, b1, "t")
    sh.line(a1 - rf, yd, a1 - rf, b1, "t")
    sh.dim_h(a0, b0 + rr, a1, b0 + rr, b0 - 8, "170 ±0,5")
    sh.dim_h(a0 + rf, b1, a1 - rf, b1, b1 + 11, f"{n(SIDE_L)} (Seite)")
    sh.dim_h(a0, b1, a0 + rf, b1, b1 + 5, n(T - FALZ_T), 2.4)
    sh.text(a0 + 2, b0 + 3.5 + 9 * s, "vorne", 2.2, italic=True)
    sh.text(a1 - 2, b0 + 3.5 + 9 * s, "hinten", 2.2, "end", italic=True)
    # Draufsicht (unter der Vorderansicht)
    oy3 = 245.0
    V3 = view(ox, oy3, s)
    sh.text(ox, 153, "Draufsicht", 3.5, bold=True)
    c0, d0 = V3(0, D)
    c1, d1 = V3(W, 0)
    sh.rect(c0, d0, c1 - c0, d1 - d0, "k", rx=R_KANTE * s)
    sh.rect(c0 + rr, d0 + rr, c1 - c0 - 2 * rr, d1 - d0 - 2 * rr, "t", rx=0.5)
    top = panels["deckel"]
    for f in top.features:
        if f.get("pocket") == "innen":
            continue
        cx, cy = V3(f["u"], f["v"])
        sh.circle(cx, cy, f["d"] / 2 * s, "k" if f["d"] > 10 else "t")
    sh.dim_v(d0, c1, d1, c1, c1 + 8, "170 ±0,3")
    sh.text((c0 + c1) / 2, d1 + 4, "vorne", 2.2, "middle", italic=True)
    # Schnitt A-A (waagrecht bei z = 100), rechts unten
    ox4 = 175.0
    V4 = view(ox4 + W / 2 * s, oy3 - D / 2 * s, s)    # Ursprung = Boxmitte
    sh.text(ox4, 153, "Schnitt A–A (z = 100)", 3.5, bold=True)

    def wall(x0_, y0_, x1_, y1_, pat):
        a, b = V4(x0_, y1_)
        c, d = V4(x1_, y0_)
        sh.rect(a, b, c - a, d - b, "sec", fill=f"url(#{pat})")
    r = T - FALZ_T
    # Front/Rueckwand als L-Profil (Polygon), Seiten als Rechteck
    for sgn in (-1, 1):
        yo, yr, yi = sgn * D / 2, sgn * (D / 2 - r), sgn * YI
        pts = [(-W / 2, yo), (W / 2, yo), (W / 2, yr), (XI, yr), (XI, yi), (-XI, yi), (-XI, yr), (-W / 2, yr)]
        sh.poly([V4(x, y) for x, y in pts], "sec", fill="url(#h45)")
        wall(-W / 2, -SIDE_L / 2, -XI, SIDE_L / 2, "h135") if sgn < 0 else wall(XI, -SIDE_L / 2, W / 2, SIDE_L / 2, "h135")
    for sx in (-1, 1):
        for sy in (-1, 1):
            xa_, ya_ = sx * XI, sy * YI
            xb_, yb_ = sx * (XI - POST), sy * (YI - POST)
            wall(min(xa_, xb_), min(ya_, yb_), max(xa_, xb_), max(ya_, yb_), "hx")
    q0 = V4(-W / 2, -D / 2)
    # Detailkreis Z
    zc = V4(-W / 2 + 10, -D / 2 + 10)
    sh.circle(zc[0], zc[1], 9, "t")
    sh.text(zc[0] + 9, zc[1] + 9, "Z", 4, bold=True)
    sh.dim_h(*V4(-XI, -YI), *V4(XI, -YI), V4(0, -YI)[1] - 10, "152 innen")
    sh.text(V4(0, -D / 2)[0], V4(0, -D / 2)[1] + 5, "vorne", 2.2, "middle", italic=True)
    # Schnittmarken A in der Vorderansicht
    ya_ = V(0, 100)[1]
    sh.section_mark(x0 - 4, ya_, "A", 0, 1)
    sh.section_mark(x1 + 4, ya_, "A", 0, 1)

    # Detail Z 3:1 (Ecke vorne links, Aufsicht)
    s5 = 3.0
    ox5, oy5 = 285.0, 112.0           # Blattpunkt der Aussenecke
    V5 = lambda x, y: (ox5 + (x + W / 2) * s5, oy5 - (y + D / 2) * s5)
    sh.text(265, 22, "Detail Z  3:1 – Eckverbindung mit Falz (Aufsicht)", 3.5, bold=True)
    L5 = 26.0
    # Front (L-Profil, abgeschnitten)
    pts = [(-W / 2, -D / 2), (-W / 2 + L5, -D / 2), (-W / 2 + L5, -YI), (-XI, -YI), (-XI, -D / 2 + r), (-W / 2, -D / 2 + r)]
    sh.poly([V5(x, y) for x, y in pts], "sec", fill="url(#h45)")
    # Seite
    pts = [(-W / 2, -D / 2 + r), (-XI, -D / 2 + r), (-XI, -D / 2 + L5), (-W / 2, -D / 2 + L5)]
    sh.poly([V5(x, y) for x, y in pts], "sec", fill="url(#h135)")
    # Eckleiste mit Fase in der Ecke
    pts = [(-XI + FASE, -YI), (-XI + POST, -YI), (-XI + POST, -YI + POST), (-XI, -YI + POST), (-XI, -YI + FASE)]
    sh.poly([V5(x, y) for x, y in pts], "sec", fill="url(#hx)")
    # Bruchkanten (Freihandlinie)
    for (xa_, ya_), (xb_, yb_) in (((-W / 2 + L5, -D / 2), (-W / 2 + L5, -YI)), ((-W / 2, -D / 2 + L5), (-XI, -D / 2 + L5))):
        pa, pb = V5(xa_, ya_), V5(xb_, yb_)
        sh.path(f"M{pa[0]:.2f} {pa[1]:.2f}Q{(pa[0] + pb[0]) / 2 + 2:.2f} {(pa[1] + pb[1]) / 2 + 2:.2f} {pb[0]:.2f} {pb[1]:.2f}", "t")
    # Leimfuge-Hinweis + Radius aussen
    a, b = V5(-W / 2, -D / 2)
    sh.leader(a + 0.6, b - 0.6, a - 12, b - 30, f"R{n(R_KANTE)}", 2.4)
    # Masse
    pA, pB = V5(-W / 2, -D / 2), V5(-XI, -D / 2)
    sh.dim_h(pA[0], pA[1], pB[0], pB[1], pA[1] + 8, f"{n(FALZ_B)} +0,2/0 (= Ist-Dicke Seite)", 2.5)
    p1, p2 = V5(-W / 2 + L5, -D / 2), V5(-W / 2 + L5, -D / 2 + r)
    sh.dim_v(p1[1], p1[0], p2[1], p2[0], p1[0] + 7, f"{n(r)} Rest", 2.6)
    p3 = V5(-W / 2 + L5, -YI)
    sh.dim_v(p2[1], p2[0], p3[1], p3[0], p1[0] + 7, f"{n(FALZ_T)} ±0,2", 2.6)
    sh.dim_v(p1[1], p1[0], p3[1], p3[0], p1[0] + 16, f"{n(T)}", 2.6)
    q1, q2 = V5(-XI, -YI + POST), V5(-XI + POST, -YI + POST)
    sh.dim_h(q1[0], q1[1], q2[0], q2[1], q1[1] - 7, f"{n(POST)} × {n(POST)}", 2.6)
    f1 = V5(-XI + FASE / 2, -YI + FASE / 2)
    sh.leader(f1[0], f1[1], q2[0] + 6, q2[1] + 6, f"Fase {n(FASE)}×45°", 2.4)
    s1 = V5(-W / 2 + T / 2, -D / 2 + L5 - 4)
    sh.text(s1[0], s1[1], "Pos. 4", 2.6, "middle", bold=True)
    s2 = V5(-W / 2 + L5 - 5, -D / 2 + r / 2)
    sh.text(s2[0], s2[1] + 1, "Pos. 2", 2.6, "middle", bold=True)
    s3 = V5(-XI + POST * 0.6, -YI + POST * 0.55)
    sh.text(s3[0], s3[1] + 1, "Pos. 6", 2.6, "middle", bold=True)
    sh.lines(265, 134, [
        "Die Seite steckt im Falz der Front: der Falz gibt die Lage vor,",
        "die Ecke wird beim Verleimen von selbst winklig und bündig.",
        "Falzbreite auf die gemessene Dicke der Seite einstellen (Probeschnitt",
        "im Reststück). Seite aussen bündig, innen darf 0–0,2 Luft bleiben.",
    ], 2.4)

    # Stueckliste
    st = [
        ["1", "1", "Deckel", "170 × 170 × 9", "Birke-MPX", "5"],
        ["2", "1", "Front", "170 × 131 × 9", "Birke-MPX", "2"],
        ["3", "1", "Rückwand", "170 × 131 × 9", "Birke-MPX", "3"],
        ["4", "2", "Seite", f"{n(SIDE_L)} × 131 × 9", "Birke-MPX", "4"],
        ["5", "1", "Boden", f"{n(panels['boden'].w)} × {n(panels['boden'].h)} × 9", "Birke-MPX", "6"],
        ["6", "4", "Eckleiste", f"{n(POST_L)} × 12 × 12", "Buche", "4"],
        ["7", "4", "Spanplattenschraube Senkkopf", "3,5 × 25", "Stahl verz.", "–"],
        ["8", "4", "Senkschraube + Bolzen M3", "M3 × 12 / 10", "Stahl/Messing", "–"],
        ["9", "4", "Distanzhülse + Schraube", "10 / 2,5 × 18", "PA / Stahl", "–"],
        ["10", "4", "Gummifuss selbstklebend", "Ø15 × 4", "Gummi", "6"],
        ["11", "–", "Holzleim", "D3", "PVAc", "–"],
        ["12", "1", "Halteplatte Lautsprecher", f"{n(G.HP)} × {n(G.HP)} × 9", "Birke-MPX", "11"],
        ["13", "1", "Moosgummi-Ring", f"Ø{n(G.FOAM[0])}/{n(G.FOAM[1])} × {n(G.FOAM[2])}", "Zellkautschuk", "11"],
        ["14", "2", "Konsole USB-C / microSD", f"{n(G.KONSOLE[0])} × {n(G.KONSOLE[1])} × 9", "Birke-MPX", "11"],
        ["15", "4", "Spanplattenschraube Senkkopf", "3 × 16", "Stahl verz.", "9"],
        ["16", "4", "Schraube Linsenkopf", "2,5 × 10", "Stahl verz.", "10"],
        ["17", "2", "Spanplattenschraube Senkkopf", "2,5 × 8", "Stahl verz.", "10"],
        ["18", "3", "Kabelbinder + Klebesockel", "2,5 × 100", "PA", "10"],
    ]
    yb = sh.table(265, 155, [8, 8, 52, 30, 26, 10], ["Pos", "Stk", "Benennung", "Abmessung", "Werkstoff", "Bl."],
                  st, size=2.25, rh=3.9, title="Stückliste (Elektronik-Kaufteile: hardware/stueckliste-box.md)")
    sh.lines(265, yb + 3.5, [
        "Multiplex Birke BB/BB 9 mm, Ist-Dicke messen; abweichend → T in gen_gehaeuse.py (Blatt 7).",
        "Kanten aussen gebrochen 0,5, wo nicht anders angegeben. Oberfläche speichelfest (EN 71-3).",
    ], 2.2)
    return sh


def sheet_wall(p, nr, pos, total):
    sh = Sheet(nr, p.key, f"{p.name}", "1:1", f"Pos. {pos}, 1 Stück")
    x0, ybot = 45.0, 236.0
    V = view(x0, ybot)
    sh.text(x0, 22, f"{p.name} – Ansicht von aussen", 3.5, bold=True)
    draw_panel(sh, p, V)
    rows, marks, yb = hole_table(sh, p, 228, 26)
    place_bubbles(sh, p, V, marks)
    xa, ya = V(0, 0)
    xb, yt = V(p.w, p.h)
    sh.dim_h(xa, ya, xb, ya, ya + 9, f"{n(p.w)} ±0,3")
    sh.dim_v(yt, xa, ya, xa, xa - 10, f"{n(p.h)} ±0,2 *")
    # Falzmasse in der Ansicht
    sh.dim_h(xa, ya, xa + FALZ_B, ya, ya + 4.5, f"{n(FALZ_B)}", 2.4)
    sh.datum(xa + p.w * 0.3, ya, "A", 0, 1)
    sh.datum(xa, ya - p.h * 0.25, "B", -1, 0)
    # Schnitt B-B bei v = 120
    cut = 120.0
    yc = V(0, cut)[1]
    sh.section_mark(xa - 4, yc, "B", 0, -1)
    sh.section_mark(xb + 4, yc, "B", 0, -1)
    ys_out = yt - 12
    wall_section(sh, p, x0, ys_out, 1.0, "B", cut)
    sh.text(x0, ys_out - T - 7, f"Schnitt B–B (bei Y = {n(cut)})", 3.0, bold=True)
    grain(sh, x0 + p.w / 2, yt + 12)
    # Detail Y 4:1 des linken Falzes
    s = 4.0
    dx, dy = 250.0, yb + 22 + T * 4.0
    sh.text(228, yb + 9, "Detail Y  4:1 – Falz (Schnitt B–B, linkes Ende)", 3.2, bold=True)
    L = 22.0
    P = lambda u, t: (dx + u * s, dy - t * s)
    pts = [P(0, 0), P(L, 0), P(L, T), P(FALZ_B, T), P(FALZ_B, T - FALZ_T), P(0, T - FALZ_T)]
    sh.poly(pts, "sec", fill="url(#h45)")
    a, b = P(L, 0), P(L, T)
    sh.path(f"M{a[0]:.2f} {a[1]:.2f}Q{a[0] + 3:.2f} {(a[1] + b[1]) / 2:.2f} {b[0]:.2f} {b[1]:.2f}", "t")
    sh.dim_h(*P(0, T - FALZ_T), *P(FALZ_B, T), P(0, T)[1] - 6, f"{n(FALZ_B)} +0,2/0 = Ist-Dicke Seite", 2.5)
    sh.dim_v(P(0, T)[1], P(FALZ_B, T)[0], P(0, T - FALZ_T)[1], P(0, T - FALZ_T)[0], dx - 6, f"{n(FALZ_T)} ±0,2", 2.5)
    sh.dim_v(P(0, T - FALZ_T)[1], P(0, 0)[0], P(0, 0)[1], P(0, 0)[0], dx - 6, f"{n(T - FALZ_T)}", 2.5)
    sh.dim_v(P(L, T)[1], P(L, T)[0], P(L, 0)[1], P(L, 0)[0], P(L, 0)[0] + 8, f"{n(T)} (Ist)", 2.5)
    sh.text(P(L / 2, 0)[0] + 10, P(0, 0)[1] + 4, "aussen", 2.3, italic=True)
    sh.text(P(L / 2, 0)[0] + 10, P(0, T)[1] - 1.5, "innen", 2.3, italic=True)
    ny = P(0, 0)[1] + 12
    note = [
        "**Hinweise",
        "* Front, Rückwand und beide Seiten in EINEM Anschlag auf Höhe schneiden",
        "  (untereinander ≤ 0,1 mm), sonst liegt der Deckel nicht satt auf.",
        "Falz: Tischkreissäge (2 Schnitte, Probeschnitt im Reststück) oder Oberfräse",
        "mit Falzfräser und Anschlag. Falz über die ganze Höhe, beide senkrechten Kanten.",
        "Bohren immer mit Opferbrett unter dem Teil (keine Ausrisse aussen).",
        "Gestrichelt = von innen, nicht durchbohren. Kreise mit Ziffer → Tabelle.",
    ]
    if p.key == "front":
        note.append("Lautsprecher und LED-Ring zentrisch auf Mitte Gitter (X 85 / Y 68).")
    else:
        note.append("Taschen 6 tief: Restwand 3 mm, damit USB-C-Stecker und Karte reichen.")
    sh.lines(228, ny, note, 2.4)
    return sh


def sheet_sides(total):
    sh = Sheet(4, "seite", "Seiten und Eckleisten", "1:1", "Pos. 4 (2×), Pos. 6 (4×)")
    x0, ybot = 45.0, 236.0
    V = view(x0, ybot)
    sh.text(x0, 22, "Pos. 4  Seite links / rechts (2 ×, gleich) – keine Bohrungen", 3.5, bold=True)
    xa, ya = V(0, 0)
    xb, yt = V(SIDE_L, H - T)
    sh.rect(xa, yt, xb - xa, ya - yt, "k")
    sh.dim_h(xa, ya, xb, ya, ya + 9, f"{n(SIDE_L)} ±0,2")
    sh.dim_v(yt, xa, ya, xa, xa - 10, f"{n(H - T)} ±0,2 *")
    grain(sh, (xa + xb) / 2, (ya + yt) / 2)
    # Schnitt (Dicke)
    sh.rect(xa, yt - 20, xb - xa, T, "sec", fill="url(#h135)")
    sh.text(xa, yt - 24, "Draufsicht Kante", 2.8, bold=True)
    sh.dim_v(yt - 20, xb, yt - 20 + T, xb, xb + 6, f"{n(T)} Ist", 2.5)
    sh.lines(xa, 150, [], 2.4)
    # Eckleiste
    ex, ey = 240.0, 60.0
    s = 1.0
    sh.text(228, 22, "Pos. 6  Eckleiste (4 ×), Buche 12 × 12", 3.5, bold=True)
    sh.rect(ex, ey, POST, POST_L, "k")
    sh.line(ex + FASE, ey, ex + FASE, ey + POST_L, "t")
    sh.dim_v(ey, ex, ey + POST_L, ex, ex - 8, f"{n(POST_L)} 0/−0,3")
    sh.dim_h(ex, ey + POST_L, ex + POST, ey + POST_L, ey + POST_L + 8, n(POST))
    sh.text(ex + POST + 3, ey + 4, "oben: bündig mit Oberkante Wände", 2.4)
    sh.text(ex + POST + 3, ey + POST_L - 1, f"unten: endet {n(T)} über Unterkante (Boden)", 2.4)
    # Querschnitt 4:1
    s4 = 4.0
    qx, qy = 330.0, 70.0
    sh.text(310, 50, "Querschnitt 4:1", 3.0, bold=True)
    pts = [(FASE, 0), (POST, 0), (POST, POST), (0, POST), (0, FASE)]
    sh.poly([(qx + u * s4, qy + v * s4) for u, v in pts], "sec", fill="url(#hx)")
    sh.dim_h(qx, qy + POST * s4, qx + POST * s4, qy + POST * s4, qy + POST * s4 + 8, f"{n(POST)} ±0,2", 2.6)
    sh.dim_v(qy, qx + POST * s4, qy + POST * s4, qx + POST * s4, qx + POST * s4 + 8, f"{n(POST)} ±0,2", 2.6)
    sh.leader(qx + FASE * s4 / 2, qy + FASE * s4 / 2, qx - 6, qy - 8, f"Fase {n(FASE)}×45°", 2.6)
    sh.text(qx - 2, qy + POST * s4 + 18, "Fase zeigt in die Gehäuseecke (Platz für Leim", 2.4)
    sh.text(qx - 2, qy + POST * s4 + 21.5, "und Falzkante); die zwei Flächen daneben werden verleimt.", 2.4)
    sh.lines(228, 205, [
        "**Hinweise",
        "* Wandhöhe für Front, Rückwand und Seiten im selben Anschlag schneiden.",
        "Die Seiten haben keine Bearbeitung: Länge = Aussentiefe − 2 × Restdicke am Falz",
        f"= {n(D)} − 2 × {n(T - FALZ_T)} = {n(SIDE_L)}. Mit anderer Ist-Dicke Blatt 7 beachten.",
        "Seiten nach dem Falzen zuschneiden und im Falz probestecken (Trockenprobe).",
        "Eckleisten: gerade Enden (Kappsäge/Gehrungslade), Länge alle 4 gleich.",
        "Buche statt Kiefer: die Bodenschrauben sitzen im Hirnholz und halten in Buche",
        "auch nach mehrmaligem Öffnen. Vorbohren Ø2,5 × 20 tief, mittig (6 / 6).",
        "Einleimen siehe Blatt 8, Schritt 6 (Boden als Anschlag).",
    ], 2.4)
    return sh


def sheet_top(p, total):
    sh = Sheet(5, "deckel", "Deckel", "1:1", "Pos. 1, 1 Stück")
    x0, ybot = 40.0, 240.0
    V = view(x0, ybot)
    sh.text(x0, 22, "Deckel – Ansicht von oben (aussen)", 3.5, bold=True)
    draw_panel(sh, p, V)
    xa, ya = V(0, 0)
    xb, yt = V(p.w, p.h)
    sh.rect(xa + R_DECKEL, yt + R_DECKEL, p.w - 2 * R_DECKEL, p.h - 2 * R_DECKEL, "t", rx=0.5)
    rows, marks, yb = hole_table(sh, p, 228, 26)
    place_bubbles(sh, p, V, marks)
    sh.dim_h(xa, ya, xb, ya, ya + 9, f"{n(p.w)} 0/−0,2 **")
    sh.dim_v(yt, xb, ya, xb, xb + 9, f"{n(p.h)} 0/−0,2 **")
    sh.datum(xa + p.w * 0.3, ya, "A", 0, 1)
    sh.datum(xa, ya - p.h * 0.2, "B", -1, 0)
    sh.text((xa + xb) / 2, ya + 15, "vorne (Front)", 2.4, "middle", italic=True)
    # Schnitt C-C durch Mulde
    cv = G.SPOT[1] + D / 2
    yc = V(0, cv)[1]
    sh.section_mark(xa - 4, yc, "C", 0, -1)
    sh.section_mark(xb + 12, yc, "C", 0, -1)
    s = 1.0
    ys_top = 38.0
    md = G.SPOT_DEPTH
    mu0, mu1 = W / 2 + G.SPOT[0] - G.SPOT_D / 2, W / 2 + G.SPOT[0] + G.SPOT_D / 2
    R = R_DECKEL
    pts = [(0, T)]
    for i in range(0, 91, 10):
        a = math.radians(180 - i)
        pts.append((R + R * math.cos(a), T - R + R * math.sin(a)))
    pts += [(mu0, T), (mu0, T - md), (mu1, T - md), (mu1, T)]
    for i in range(90, -1, -10):
        a = math.radians(i)
        pts.append((p.w - R + R * math.cos(a), T - R + R * math.sin(a)))
    pts += [(p.w, 0), (0, 0)]
    P = lambda u, t: (x0 + u * s, ys_top + (T - t) * s)
    sh.poly([P(u, t) for u, t in pts], "sec", fill="url(#h45)")
    sh.text(x0 - 2, ys_top + 6, "C–C", 4, "end", bold=True)
    sh.dim_h(*P(mu0, T - md), *P(mu1, T - md), ys_top - 8, f"Ø{n(G.SPOT_D)} +1/0", 2.5)
    sh.leader(*P(mu0 + 4, T - md), P(14, T)[0], ys_top - 2, f"Tiefe {n(md)} ±0,3, Grund eben", 2.4)
    sh.leader(*P(p.w - R * 0.3, T - R * 0.3), P(p.w - 25, T)[0], ys_top - 8, f"R{n(R)} umlaufend (nach Verleimen)", 2.4)
    sh.text(x0, ys_top + T + 5, "unten = Leimfläche auf Wänden und Eckleisten (nicht ölen)", 2.3, italic=True)
    grain(sh, x0 + p.w / 2, ya - 8)
    sh.lines(228, yb + 6, [
        "**Hinweise",
        "** Deckel ZULETZT zuschneiden: Rahmen (Front, Rückwand, Seiten) erst",
        "   verleimen, Ist-Aussenmass messen, Deckel auf dieses Mass 0/−0,2 schneiden.",
        "   Bohrlagen gelten ab Mitte: bei anderem Ist-Mass alle X/Y um die halbe",
        "   Differenz verschieben (Schablone zentrisch auflegen).",
        "Mulde mit Forstner Ø70 (oder Oberfräse mit Zirkel), Tiefenanschlag 2 mm.",
        "Erst Mulde, dann Durchgangsbohrungen. Opferbrett unterlegen.",
        "Vorbohrungen PN5180 (4×) nur von innen, Lage am Modul prüfen.",
        "Ansenkung Drehgeber Ø20 × 6 und Taster Ø34 × 3 von innen koaxial (erst durch).",
        f"Kante oben R{n(R_DECKEL)} erst nach dem Aufleimen fräsen/schleifen.",
    ], 2.4)
    return sh


def sheet_bottom(p, total):
    sh = Sheet(6, "boden", "Boden", "1:1", "Pos. 5, 1 Stück")
    x0, ybot = 45.0, 236.0
    V = view(x0, ybot)
    sh.text(x0, 22, "Boden – Ansicht von unten (aussen)", 3.5, bold=True)
    draw_panel(sh, p, V)
    xa, ya = V(0, 0)
    xb, yt = V(p.w, p.h)
    ox = -XI + BODEN_LUFT
    oy = YI - BODEN_LUFT
    for fx, fy in G.FEET:
        cx, cy = V(fx - ox, oy - fy)
        sh.circle(cx, cy, 7.5, "r")
    for sx in (-1, 1):
        for sy in (-1, 1):
            cx, cy = V(sx * (XI - POST / 2) - ox, oy - sy * (YI - POST / 2))
            sh.rect(cx - POST / 2, cy - POST / 2, POST, POST, "h")
    rows, marks, yb = hole_table(sh, p, 228, 26)
    fr = []
    for i, (fx, fy) in enumerate(G.FEET):
        fr.append([str(len(rows) + i + 1), "Gummifuss aufkleben", n(fx - ox), n(oy - fy), "", "Ø15 (Marke)", "—",
                   "aussen", "—", "±1"])
    sh.table(228, yb + 4, HOLE_W, HOLE_H, fr, size=2.1, rh=4.4)
    yb += 4 + 4.4 * (len(fr) + 1)
    place_bubbles(sh, p, V, marks)
    for i, (fx, fy) in enumerate(G.FEET):
        cx, cy = V(fx - ox, oy - fy)
        sh.bubble(cx, cy, len(rows) + i + 1)
    sh.dim_h(xa, ya, xb, ya, ya + 9, f"{n(p.w)} ±0,3 ***")
    sh.dim_v(yt, xa, ya, xa, xa - 10, f"{n(p.h)} ±0,3 ***")
    sh.datum(xa + p.w * 0.3, ya, "A", 0, 1)
    sh.datum(xa, ya - p.h * 0.2, "B", -1, 0)
    sh.text((xa + xb) / 2, yt - 4, "vorne (Front)", 2.4, "middle", italic=True)
    sh.lines(228, yb + 6, [
        "**Hinweise",
        f"*** Boden nach dem Verleimen des Rahmens zuschneiden: Ist-Innenmass − {n(2 * BODEN_LUFT)}",
        f"    (Luft {n(BODEN_LUFT)} je Seite). Bohrlagen ab Mitte, wie beim Deckel.",
        "Gestrichelte Quadrate: Lage der Eckleisten (darüber, innen).",
        "Schraubenlöcher Ø4 durch, aussen 90° senken bis Kopf bündig.",
        "Eckleisten erst mit eingelegtem Boden anbohren: Ø2,5 durch die",
        "Bodenbohrung 20 tief vorbohren (Bohrung fluchtet sicher).",
        "Platinenbolzen M3 × 10 von innen, Senkschraube M3 × 12 von aussen.",
        "Gummifüsse rot: liegen frei von allen Schraubenköpfen (Wartung ohne Ablösen).",
        "Orientierung: eine Ecke innen mit «V» (vorne) anzeichnen.",
    ], 2.4)
    return sh


def sheet_tolerances(panels, total):
    sh = Sheet(7, "toleranz", "Toleranzen, Passungen und Prüfplan", "–", "alle Positionen")
    yb = sh.table(30, 28, [62, 38, 80], ["Merkmal", "Toleranz", "Bemerkung"], [
        ["Zuschnitt Länge/Breite (≤ 200)", "±0,3", "Formatkreissäge / Tischkreissäge mit Anschlag"],
        ["Gleiche Teile untereinander", "≤ 0,1", "im selben Anschlag schneiden (Wände, Eckleisten)"],
        ["Winkligkeit Zuschnitt", "≤ 0,3 / 170", "Diagonalen messen, Differenz ≤ 0,4"],
        ["Bohrungslage (Schablone)", "±0,5", "Körnerpunkt, Bohrständer"],
        ["Lochkreis / Lochraster", "±0,3", "zusammen mit einer Schablone bohren"],
        ["Bohrungsdurchmesser", "+0,3 / 0", "Bohrer-Nenngrösse"],
        ["Taschentiefe", "±0,3", "Tiefenanschlag; Restwand ≥ 3"],
        ["Falz Breite / Tiefe", "+0,2/0 · ±0,2", "Breite = Ist-Dicke Seite"],
        ["Unbemasste Masse", "±0,5", "Klasse «Holz fein» (projektintern)"],
        ["Kanten ohne Angabe", "gebrochen 0,5", "Schleifklotz K120"],
    ], size=2.4, rh=4.6, title="Allgemeintoleranzen (gelten, wo kein Einzelmass steht)")

    r = T - FALZ_T
    g = BODEN_LUFT
    yb2 = sh.table(30, yb + 14, [44, 30, 30, 30, 46], ["Fügestelle", "Innenteil", "Aussenteil", "Spiel", "Folge"], [
        ["Seite im Falz (Dicke)", f"{n(T)} Ist", f"{n(FALZ_B)} +0,2/0", "0 … 0,2", "aussen bündig, innen Fuge"],
        ["Seite auf Falzgrund", f"{n(SIDE_L)} ±0,2", "Falzgrund", "über Leim", "Tiefe ±0,4 gesamt"],
        ["Boden zwischen Wänden", "Innen − 1,0 ±0,2", "Innenmass", f"{n(g)} ±0,1 je S.", "leicht einlegen"],
        ["Deckel auf Rahmen", "Ist-Aussen 0/−0,2", "Rahmen", "0 … 0,2", "bündig schleifen"],
        ["Eckleiste ↔ Deckel/Boden", f"{n(POST_L)} 0/−0,3", "Wandhöhe − T", "0 … 0,3", "Leiste kürzer, nie länger"],
        ["Arcade-Taster Ø24", "Ø23,6–24", "Ø24 +0,3/0", "0 … 0,7", "Mutter klemmt"],
        ["Drehgeber M7 / Klinke M6", "Ø7 / Ø6", "Ø7 / Ø6,2 +0,3", "0 … 0,5", "Mutter aussen"],
        ["Kippschalter M6", "Ø6", "Ø6,5 +0,3", "0,5 … 0,8", "Mutter aussen"],
    ], size=2.4, rh=4.6, title="Passungen an den Fügestellen")

    # Masskette Tiefe
    s = 1.0
    kx, ky = 240.0, 40.0
    sh.text(kx, 24, "Masskette Aussentiefe (Schnitt A–A)", 3.2, bold=True)
    segs = [(r, "Rest Front"), (SIDE_L, "Seite"), (r, "Rest Rückw.")]
    x = kx
    for L, lab in segs:
        sh.rect(x, ky, L * s * 0.8, 8, "t", fill="#f3e3c8" if lab == "Seite" else "#e0c79c")
        sh.text(x + L * s * 0.4, ky + 5.3, lab if L > 20 else "", 2.4, "middle")
        x += L * s * 0.8
    # Masse
    xx = kx
    for L, lab in segs:
        sh.dim_h(xx, ky + 8, xx + L * 0.8, ky + 8, ky + 14, f"{n(L)} {'±0,2' if L > 20 else '±0,2'}", 2.4)
        xx += L * 0.8
    sh.dim_h(kx, ky, kx + D * 0.8, ky, ky - 5, f"{n(D)} = {n(SIDE_L)} + 2 × {n(r)}", 2.5)
    sh.lines(kx, ky + 24, [
        "Grösstwerte: 161 ±0,2 und 2 × Restdicke (Ist-Dicke − Falztiefe) ±0,2",
        "→ Aussentiefe 170 ±0,6 (arithmetisch), ±0,35 (statistisch).",
        "Die Breite 170 ±0,3 kommt allein aus Front/Rückwand.",
        "Darum Deckel und Boden ZULETZT nach Ist-Mass zuschneiden:",
        "die Kette schliesst sich dann am Werkstück, nicht auf dem Papier.",
    ], 2.4)

    # Ist-Dicken-Tabelle
    rows = []
    for t in (8.6, 8.8, 9.0, 9.2, 9.4):
        hw = H - t
        rows.append([n(t), n(t), n(t / 2), n(D - t), n(hw), n(2 * (W / 2 - t) - 2 * g), n(hw - t)])
    yb3 = sh.table(245, ky + 54, [18, 20, 20, 24, 24, 28, 28],
                   ["Ist-Dicke", "Falzbreite", "Falztiefe", "Seite Länge", "Wandhöhe", "Boden", "Eckleiste"], rows,
                   size=2.4, rh=4.6, title="Abhängige Masse für gemessene Plattendicke")
    sh.lines(245, yb3 + 4, [
        "Aussenmasse 170 × 170 × 140 bleiben fest; Wände, Seiten, Boden, Leisten folgen der Dicke.",
        "Ist-Dicke an 4 Stellen der Platte messen (Messschieber), Mittelwert nehmen.",
    ], 2.3)

    # Pruefplan
    yb4 = sh.table(30, yb2 + 14, [8, 56, 40, 36, 70], ["Nr", "Prüfmerkmal", "Soll", "Prüfmittel", "Zeitpunkt / Massnahme"], [
        ["P1", "Plattendicke", "9,0 ±0,3 (Ist notieren)", "Messschieber", "vor Zuschnitt → Blatt 7 Tabelle"],
        ["P2", "Wandhöhe 4 Teile gleich", f"{n(H - T)} ±0,2, Diff. ≤ 0,1", "Messschieber", "nach Zuschnitt; sonst nachschneiden"],
        ["P3", "Falz Breite/Tiefe", f"{n(FALZ_B)} +0,2/0 · {n(FALZ_T)} ±0,2", "Seite einstecken", "Probeschnitt, dann alle 4 Falze"],
        ["P4", "Trockenprobe Rahmen", "Seiten bündig, ohne Kraft", "Augenschein, Lineal", "vor dem Leimen"],
        ["P5", "Rahmen winklig", "Diagonalen innen gleich ≤ 1", "Zollstock / Leiste", "beim Spannen, sofort korrigieren"],
        ["P6", "Rahmen eben", "kippelfrei auf ebener Platte", "Tischplatte", "beim Spannen"],
        ["P7", "Ist-Aussen-/Innenmass", "notieren", "Messschieber", "nach dem Aushärten → Deckel, Boden"],
        ["P8", "Eckleisten Unterkante", f"{n(T)} über Unterkante", "Boden eingelegt", "beim Einleimen (Blatt 8, Schritt 6)"],
        ["P9", "Deckel bündig", "Überstand ≤ 0,2", "Fingerprobe, Lineal", "nach Verleimen, dann R6 fräsen"],
        ["P10", "Funktion", "Taster, Drehgeber, Buchsen passen", "Teile einsetzen", "vor dem Ölen"],
    ], size=2.4, rh=4.6, title="Prüfplan")
    return sh


def sheet_assembly(total):
    sh = Sheet(8, "montage", "Fertigungs- und Montageablauf", "–", "Baugruppe")
    col1 = [
        "**1  Material prüfen",
        "Platte 9 mm an 4 Stellen messen (P1). Weicht der Mittelwert mehr als 0,1 mm",
        "von 9,0 ab: T in gen_gehaeuse.py setzen, beide Skripte neu laufen lassen,",
        "Zeichnungen und Schablonen neu drucken.",
        "",
        "**2  Zuschnitt (Blatt 2–4)",
        "Erst Streifen in Wandhöhe 131 reissen, daraus Front, Rückwand, beide Seiten",
        "im selben Längsanschlag (P2). Dann Front/Rückwand auf 170, Seiten auf 161.",
        "Deckel und Boden noch NICHT zuschneiden (nur grob mit 5 mm Zugabe).",
        "Eckleisten 4 × 122 mit Längenanschlag; Fase 1 × 45° an einer Kante hobeln.",
        "Faserrichtung: Wände umlaufend waagrecht (Holzbild läuft um die Ecke).",
        "",
        "**3  Falze (Blatt 2, 3)",
        "Falzbreite = Ist-Dicke der Seiten, Tiefe = halbe Dicke. Probeschnitt im",
        "Reststück, Seite einstecken (P3), erst dann alle 4 Falze.",
        "",
        "**4  Bohren Front und Rückwand",
        "Schablone (schablonen/*.svg, 100 % gedruckt, 50-mm-Balken prüfen) mit",
        "Bezugskante A unten, B links auflegen, körnen. Bohrständer, Opferbrett.",
        "Durchgangsbohrungen von aussen, dann Taschen von innen koaxial.",
        "",
        "**5  Rahmen verleimen",
        "Trockenprobe (P4). Leim dünn in die Falze, Seiten einstecken, mit 2",
        "Spanngurten spannen. Diagonalen innen vergleichen (P5), auf ebener",
        "Platte (P6). Leimwulst innen sofort mit feuchtem Lappen entfernen.",
        "Aushärten mindestens 1 h, belasten erst nach 24 h.",
    ]
    col2 = [
        "**6  Eckleisten einleimen (Boden als Anschlag)",
        "Bodenrohling auf Ist-Innenmass − 1 schneiden (P7), mit Klebeband umwickeln",
        "(Leimschutz) und in den Rahmen auf die Werkbank legen. Rahmen steht mit der",
        "Unterkante auf der Bank. Eckleisten mit Leim auf zwei Flächen in die Ecken",
        "stellen: unten auf dem Boden, oben bündig (P8). Mit Zwingen andrücken.",
        "",
        "**7  Boden fertigen (Blatt 6)",
        "Boden mittig einlegen, Bohrungen Ø4 durch, Eckleisten durch die Bohrung",
        "Ø2,5 × 20 vorbohren. Senkungen aussen. Bolzenlöcher M3 nach Schablone.",
        "",
        "**8  Deckel fertigen (Blatt 5)",
        "Ist-Aussenmass des Rahmens messen (P7), Deckel auf dieses Mass 0/−0,2",
        "schneiden. Mulde, Bohrungen, Ansenkung, Vorbohrungen nach Schablone.",
        "",
        "**9  Deckel aufleimen",
        "Rahmen kopfüber auf den Deckel (Unterseite oben) stellen, gegen einen",
        "Anschlagwinkel (zwei Leisten 90° auf einer Platte) schieben: zwei Seiten",
        "liegen damit sicher bündig. Leim auf Wandkanten und Leistenköpfe, Gewichte",
        "oder Zwingen. Nach dem Aushärten bündig schleifen (P9).",
        "",
        "**10  Kanten und Oberfläche",
        "Deckel oben R6 (Abrundfräser mit Anlaufring), senkrechte Ecken R2,",
        "übrige Kanten 0,5 brechen. Schleifen K120 → K180. Öl/Lack nach EN 71-3,",
        "Leimfläche und Tascheninnenseiten nicht nötig.",
        "",
        "**11  Bauteile einbauen (Blatt 9–11), Funktionsprobe (P10)",
        "Hilfsteile Pos. 12–14 fertigen, Konsolen einleimen. Bauteile nach Befestigungsliste",
        "einsetzen, Platine auf Bolzen, Boden einschrauben. Box steht kippelfrei.",
    ]
    sh.lines(30, 30, col1, 2.7, lh=4.25)
    sh.lines(225, 30, col2, 2.7, lh=4.25)
    # Lehren-Skizze: Anschlagwinkel
    bx, by = 60.0, 160.0
    sh.text(30, 155, "Hilfsmittel", 3.2, bold=True)
    sh.rect(bx, by + 8, 70, 50, "t", fill="#f4ead8")
    sh.rect(bx, by + 8, 70, 5, "k", fill="#c99a5b")
    sh.rect(bx, by + 13, 5, 45, "k", fill="#c99a5b")
    sh.rect(bx + 5, by + 13, 40, 32, "h")
    sh.text(bx + 25, by + 30, "Deckel", 2.4, "middle")
    sh.text(bx, by + 64, "Anschlagwinkel für Schritt 9", 2.5, bold=True)
    sh.text(bx, by + 68, "Platte + 2 Leisten, mit Winkel ausgerichtet", 2.3)
    # Bodenlehre
    cx, cy = 150.0, by + 8
    sh.rect(cx, cy + 36, 60, 4, "k", fill="#ddd")
    sh.rect(cx + 4, cy + 32, 52, 4, "sec", fill="url(#h135)")
    sh.rect(cx + 4, cy, 6, 32, "sec", fill="url(#hx)")
    sh.rect(cx + 50, cy, 6, 32, "sec", fill="url(#hx)")
    sh.rect(cx, cy - 4, 4, 40, "sec", fill="url(#h45)")
    sh.rect(cx + 56, cy - 4, 4, 40, "sec", fill="url(#h45)")
    sh.text(cx + 30, cy + 35, "Boden (umklebt)", 2.2, "middle")
    sh.text(cx + 30, cy + 44, "Werkbank", 2.2, "middle")
    sh.text(cx, cy + 56, "Boden als Anschlag für Schritt 6", 2.5, bold=True)
    sh.text(cx, cy + 60, "Leisten stehen auf dem Boden → genau 9 mm Rücksprung", 2.3)
    return sh


# ---------------------------------------------------------------- Einbau der Bauteile (Blatt 9-11)
GREY, DARK, BLUE, METAL, FOAMC, WOOD2 = "#e4e4e4", "#3a3a3a", "#9fb8e0", "#c9ccd0", "#555555", "#f1dcb4"


def cell_section(sh, M, ybr, zbr, solid, pat="h45"):
    """Schnittflaeche aus Rasterzellen: solid(y, z) fuer Zellmitten. Fuellt Zellen, zieht nur Aussenkanten."""
    ybr, zbr = sorted(set(ybr)), sorted(set(zbr))
    ny, nz = len(ybr) - 1, len(zbr) - 1
    S = [[solid((ybr[i] + ybr[i + 1]) / 2, (zbr[j] + zbr[j + 1]) / 2) for j in range(nz)] for i in range(ny)]
    for i in range(ny):
        for j in range(nz):
            if S[i][j]:
                a, b = M(ybr[i], zbr[j + 1])
                c, d = M(ybr[i + 1], zbr[j])
                sh.add(f'<rect x="{min(a, c):.3f}" y="{min(b, d):.3f}" width="{abs(c - a) + 0.02:.3f}" '
                       f'height="{abs(d - b) + 0.02:.3f}" style="fill:url(#{pat});stroke:none"/>')
    for i in range(ny):
        for j in range(nz):
            if not S[i][j]:
                continue
            if i == 0 or not S[i - 1][j]:
                sh.line(*M(ybr[i], zbr[j]), *M(ybr[i], zbr[j + 1]), "k")
            if i == ny - 1 or not S[i + 1][j]:
                sh.line(*M(ybr[i + 1], zbr[j]), *M(ybr[i + 1], zbr[j + 1]), "k")
            if j == 0 or not S[i][j - 1]:
                sh.line(*M(ybr[i], zbr[j]), *M(ybr[i + 1], zbr[j]), "k")
            if j == nz - 1 or not S[i][j + 1]:
                sh.line(*M(ybr[i], zbr[j + 1]), *M(ybr[i + 1], zbr[j + 1]), "k")


def mapper(ox, oy, y0, z0, s):
    return lambda y, z: (ox + (y - y0) * s, oy - (z - z0) * s)


def prect(sh, M, y0, z0, y1, z1, fill, c="k"):
    a, b = M(min(y0, y1), max(z0, z1))
    c2, d = M(max(y0, y1), min(z0, z1))
    sh.rect(a, b, c2 - a, d - b, c, fill=fill)


def ppoly(sh, M, pts, fill, c="k"):
    sh.poly([M(y, z) for y, z in pts], c, fill=fill)


def brk(sh, M, y0, y1, z, vertical=False):
    """Bruchlinie (Freihand) quer zum Teil."""
    if vertical:
        a, b = M(z, y0)
        c, d = M(z, y1)
    else:
        a, b = M(y0, z)
        c, d = M(y1, z)
    mx, my = (a + c) / 2, (b + d) / 2
    sh.path(f"M{a:.2f} {b:.2f}Q{(a + mx) / 2:.2f} {(b + my) / 2 - 1.5:.2f} {mx:.2f} {my:.2f}"
            f"T{c:.2f} {d:.2f}", "t")


def label(sh, M, y, z, tx, ty, txt, anchor="start", size=2.5):
    x, yy = M(y, z)
    sh.circle(x, yy, 0.5, "d", fill="#000")
    sh.line(x, yy, tx, ty, "d")
    w = len(txt) * size * 0.5
    x2 = tx + w if anchor == "start" else tx - w
    sh.line(tx, ty, x2, ty, "d")
    sh.text(min(tx, x2), ty - 0.8, txt, size)


def labels(sh, M, items, tx, y_min=0.0, dy=5.5, size=2.4):
    """Beschriftungen rechts neben einem Schnitt: nach Hoehe sortiert, ohne Ueberlappung."""
    pts = sorted(((M(y, z), txt) for y, z, txt in items), key=lambda t: t[0][1])
    last = y_min - dy
    for (x, yy), txt in pts:
        ty = max(yy, last + dy)
        last = ty
        label(sh, lambda a, b: (a, b), x, yy, tx, ty, txt, size=size)


def screw_cs(sh, M, y_head, z, length, d, direction=1, head_d=None, hidden=False):
    """Senkkopfschraube entlang y: Kopf bei y_head, Spitze in Richtung direction."""
    head_d = head_d or 2 * d
    c = "h" if hidden else "t"
    hd = (head_d - d) / 2
    y1 = y_head + direction * hd
    y2 = y_head + direction * length
    pts = [(y_head, z - head_d / 2), (y1, z - d / 2), (y2 - direction * d / 2, z - d / 2), (y2, z),
           (y2 - direction * d / 2, z + d / 2), (y1, z + d / 2), (y_head, z + head_d / 2)]
    sh.poly([M(a, b) for a, b in pts], c, fill=None if hidden else METAL)


def sheet_mount_front(panels, total):
    sh = Sheet(9, "einbau-front", "Einbau der Bauteile: Front und Deckel", "2:1 / 1:1", "Pos. 1, 2, 12, 13")
    # ---- Schnitt D-D: Front bei x = 0, 2:1. y nach rechts (innen), z nach oben
    s = 2.0
    y0, z0 = -88.0, 26.0
    M = mapper(36, 214, y0, z0, s)
    sh.text(30, 24, "Schnitt D–D  2:1  (Front bei x = 0, Blick von links)", 3.3, bold=True)
    zc = G.SPK_Z
    pr = G.SPK_POCKET[0] / 2
    py = -YI - G.SPK_POCKET[1]
    grid_z = [zc + k * 6.5 * math.sqrt(3) for k in (-1, 0, 1)]
    holes = [(zz - 2, zz + 2) for zz in grid_z]
    zbr = [28, 108, zc - pr, zc + pr] + [h for hh in holes for h in hh]
    ybr = [-D / 2, -YI, py]

    def front_solid(y, z):
        if any(a < z < b for a, b in holes):
            return False
        if y > py and abs(z - zc) < pr:
            return False
        return True
    cell_section(sh, M, ybr, zbr, front_solid)
    brk(sh, M, -D / 2 - 1, -YI + 1, 28)
    brk(sh, M, -D / 2 - 1, -YI + 1, 108)
    # LED-Ring (LEDs zur Front) und Lautsprecher
    for sg in (1, -1):
        r0, r1 = G.RING_ID / 2, G.RING_OD / 2
        prect(sh, M, py + 1.6, zc + sg * r0, py + 3.2, zc + sg * r1, DARK)
        prect(sh, M, py, zc + sg * (G.RING_LED_R - 2.5), py + 1.6, zc + sg * (G.RING_LED_R + 2.5), "#ffd9a0", "t")
        prect(sh, M, py + 3.2, zc + sg * 23, -YI, zc + sg * pr, FOAMC, "t")
        fa = G.HP_FASE if sg < 0 else 0.0          # Fase nur unten innen (Platz fuer die Zelle)
        prof = [(-YI, zc + sg * G.HP_HOLE / 2), (-YI + T, zc + sg * G.HP_HOLE / 2), (-YI + T, zc + sg * (G.HP / 2 - fa)),
                (-YI + T - fa, zc + sg * G.HP / 2), (-YI, zc + sg * G.HP / 2)]
        sh.poly([M(y, z) for y, z in prof], "sec", fill="url(#h135)")
        screw_cs(sh, M, -YI + T, zc + sg * G.HP_SCREW, 16, 3, -1, 6, hidden=True)
    spk = [(py, 25), (py + 3, 25), (py + 3, 22), (py + 18, 16), (py + 28, 16)]
    pts = spk + [(y, -z) for y, z in reversed(spk)]
    ppoly(sh, M, [(y, zc + z) for y, z in pts], GREY)
    sh.line(*M(py + 3, zc + 22), *M(py + 3, zc - 22), "t")
    sh.path("M{:.2f} {:.2f}Q{:.2f} {:.2f} {:.2f} {:.2f}".format(*M(py + 2, zc + 20), *M(py + 12, zc), *M(py + 2, zc - 20)), "t")
    # Akkuhalter (Oberkante) unten
    prect(sh, M, -74, 26, -44, 31, "#2a2a2a", "t")
    cell = [(-59 + 13 * math.sin(math.radians(i)), 24 + 13 * math.cos(math.radians(i))) for i in range(-80, 81, 8)]
    ppoly(sh, M, cell, "#7fb7c0", "t")
    brk(sh, M, -75, -43, 26)
    # Beschriftung
    labels(sh, M, [
        (-D / 2 + 2, 92, "Front Pos. 2 (geschnitten)"),
        (py + 0.8, zc + pr - 1.5, f"Tasche Ø{n(G.SPOT_D * 0 + G.SPK_POCKET[0])} × {n(G.SPK_POCKET[1])} von innen"),
        (py + 0.8, zc + G.RING_LED_R, "LED-Ring 24 × WS2812, LEDs zur Front"),
        (-YI - 0.6, zc + 24, f"Moosgummi-Ring Pos. 13 ({n(G.FOAM[2])} mm, leicht gepresst)"),
        (-YI + 4.5, zc + 33, f"Halteplatte Pos. 12 ({n(G.HP)} × {n(G.HP)} × {n(T)})"),
        (-YI + 1, zc - G.HP_SCREW, f"4 × Spanplattenschraube 3 × 16 (bei x = ±{n(G.HP_SCREW)})"),
        (py + 20, zc + 5, "Lautsprecher 50 mm, Rand liegt in der Tasche"),
        (-D / 2 + 2, grid_z[1], "Gitter Ø4 (Schall geht nach vorne)"),
        (-60, 29, "Akkuhalter 26650"),
        (-59, 34, "Zelle: rund 1 mm Luft zur Fase der Halteplatte"),
    ], 150, y_min=40)
    # Masse
    a = M(-YI, zc + G.HP / 2)
    b = M(-YI + T, zc + G.HP / 2)
    sh.dim_h(a[0], a[1], b[0], b[1], a[1] - 6, n(T), 2.4)
    p1, p2 = M(-D / 2, zc - pr), M(py, zc - pr)
    p3 = M(-YI, zc - pr)
    sh.dim_h(p2[0], p2[1], p3[0], p3[1], M(0, 30)[1] + 0, n(G.SPK_POCKET[1]), 2.4)
    q1, q2 = M(-YI + T, zc + G.HP / 2), M(-YI + T, zc - G.HP / 2)
    sh.dim_v(q1[1], q1[0], q2[1], q2[0], q1[0] + 10, n(G.HP), 2.4)
    q3, q4 = M(-YI + T, zc + G.HP_HOLE / 2), M(-YI + T, zc - G.HP_HOLE / 2)
    sh.dim_v(q3[1], q3[0], q4[1], q4[0], q1[0] + 4, f"Ø{n(G.HP_HOLE)}", 2.4)
    r1_, r2_ = M(-D / 2, zc + pr), M(-D / 2, zc - pr)
    sh.dim_v(r1_[1], r1_[0], r2_[1], r2_[0], r1_[0] - 6, f"Ø{n(G.SPK_POCKET[0])}", 2.4)

    # ---- Schnitt E-E: Deckel bei x = 0 durch den Play-Taster, 1:1
    s2 = 1.0
    M2 = mapper(240, 100, -88, 100, s2)
    sh.text(232, 30, "Schnitt E–E  1:1  (Deckel bei x = 0, Blick von links)", 3.3, bold=True)
    by_ = G.BTN_Y
    br, nr, nd = G.BTN_D / 2, G.BTN_NUT[0] / 2, G.BTN_NUT[1]
    mu0, mu1 = G.SPOT[1] - G.SPOT_D / 2, G.SPOT[1] + G.SPOT_D / 2
    zi = G.Z_TOP_IN

    def top_solid(y, z):
        if z > zi:     # Deckel
            if abs(y - by_) < br:
                return False
            if abs(y - by_) < nr and z < zi + nd:
                return False
            if mu0 < y < mu1 and z > H - G.SPOT_DEPTH:
                return False
            return True
        return y < -YI   # Front
    cell_section(sh, M2, [-D / 2, -YI, by_ - nr, by_ - br, by_ + br, by_ + nr, mu0, mu1, 60],
                 [128, zi, zi + nd, H - G.SPOT_DEPTH, H], top_solid)
    brk(sh, M2, zi - 1, H + 1, 60, vertical=True)
    brk(sh, M2, -D / 2 - 1, -YI + 1, 128)
    # Taster
    prect(sh, M2, by_ - 15, H, by_ + 15, H + 2.5, "#f4f4f4")
    prect(sh, M2, by_ - 11, H + 2.5, by_ + 11, H + 6, "#7fc79a")
    prect(sh, M2, by_ - br + 0.3, zi - 9, by_ + br - 0.3, H, GREY, "t")
    prect(sh, M2, by_ - 15, zi - 2, by_ + 15, zi + nd, "#bdbdbd")
    prect(sh, M2, by_ - 10, zi - 25, by_ + 10, zi - 9, "#2b2b2b", "t")
    # PN5180 auf Distanzhuelsen (Huelsen/Schrauben bei x = ±38,5: hinter der Schnittebene)
    pz0 = zi - 10 - 1.6
    prect(sh, M2, G.SPOT[1] - G.PN5180[1] / 2, pz0, G.SPOT[1] + G.PN5180[1] / 2, pz0 + 1.6, BLUE)
    for yy in (G.SPOT[1] - G.PN5180[1] / 2 + 4, G.SPOT[1] + G.PN5180[1] / 2 - 4):
        prect(sh, M2, yy - 2.5, pz0 + 1.6, yy + 2.5, zi, "none", "h")
        a, b = M2(yy, pz0 - 1.5)
        c, d = M2(yy, pz0 + 1.6 + 10 + G.PN_SCREW[1] - 0.6)
        sh.line(a, b, c, d, "h")
        prect(sh, M2, yy - 2.2, pz0 - 1.7, yy + 2.2, pz0, "none", "h")
    # Figur (Beispiel) gestrichelt
    prect(sh, M2, G.SPOT[1] - 22.5, H - G.SPOT_DEPTH, G.SPOT[1] + 22.5, H + 4, "none", "h")
    ee = [
        (by_ + 13, H + 1.2, "Arcade-Taster 24 mm, Kragen aussen"),
        (by_ + 14, zi + 1, f"Mutter in Ansenkung Ø{n(G.BTN_NUT[0])} × {n(G.BTN_NUT[1])}: 6 mm Holz"),
        (by_ + 6, zi - 18, "Mikroschalter (Litzen zu J6)"),
        (G.SPOT[1] + 15, H + 3, f"Mulde Ø{n(G.SPOT_D)} × {n(G.SPOT_DEPTH)}, Figur gestrichelt"),
        (G.SPOT[1] + G.PN5180[1] / 2 - 4, pz0 + 6, "Distanzhülse 10 + Schraube 2,5 × 18 (x = ±38,5)"),
        (30, pz0 + 0.8, "PN5180 (Leser), Antenne nach oben, 9 mm unter der Figur"),
    ]
    for i, (yy, zz, txt) in enumerate(sorted(ee, key=lambda t: M2(t[0], t[1])[0])):
        label(sh, M2, yy, zz, 238 + (i % 2) * 70, 112 + (i // 2) * 6, txt, size=2.3)
    sh.dim_v(*[M2(G.SPOT[1] + 20, zi)[1], M2(G.SPOT[1] + 20, zi)[0], M2(G.SPOT[1] + 20, pz0 + 1.6)[1],
               M2(G.SPOT[1] + 20, pz0 + 1.6)[0]], M2(G.SPOT[1] + 20, 0)[0], "10", 2.4)

    # ---- Detail F: Drehgeber, 2:1 (Schnitt bei y = 55, Blick von vorne)
    s3 = 2.0
    kx = G.KNOB[0]
    M3 = mapper(244, 247, kx - 18, 118, s3)
    sh.text(236, 150, "Detail F  2:1  Drehgeber EC11", 3.0, bold=True)
    kp, kd = G.KNOB_POCKET[0] / 2, G.KNOB_POCKET[1]

    def knob_solid(x, z):
        if abs(x - kx) < 3.5:
            return False
        if abs(x - kx) < kp and z < zi + kd:
            return False
        return True
    cell_section(sh, M3, [kx - 16, kx - kp, kx - 3.5, kx + 3.5, kx + kp, kx + 16], [zi, zi + kd, H], knob_solid)
    brk(sh, M3, zi - 1, H + 1, kx - 16, vertical=True)
    brk(sh, M3, zi - 1, H + 1, kx + 16, vertical=True)
    prect(sh, M3, kx - 6, zi + kd - 7, kx + 6, zi + kd, GREY)          # Koerper
    prect(sh, M3, kx - 3.5, zi + kd, kx + 3.5, H + 2, METAL, "t")        # Gewindebuchse
    prect(sh, M3, kx - 4.8, H, kx + 4.8, H + 2, "#a9adb2", "t")          # Mutter
    prect(sh, M3, kx - 3, H + 2, kx + 3, H + 16, METAL, "t")             # Achse
    ppoly(sh, M3, [(kx - 15, H + 2.5), (kx + 15, H + 2.5), (kx + 14, H + 17), (kx - 14, H + 17)], "#8a6a50")
    prect(sh, M3, kx - 6, H + 2.5, kx + 6, H + 6, "#fff", "h")
    for xx in (kx - 4, kx, kx + 4):
        a, b = M3(xx, zi + kd - 7)
        sh.line(a, b, a, b + 6, "t")
    sh.text(*M3(kx - 17, H + 19), "Knopf Ø30 mit Madenschraube", 2.3)
    sh.text(*M3(kx + 18, zi + kd - 1), "Körper in Ø20 × 6", 2.3)
    sh.text(*M3(kx + 18, zi - 3), "Restholz 3: Buchse M7", 2.3)
    sh.text(*M3(kx + 18, zi - 6), "+ Mutter reichen durch", 2.3)

    # ---- Detail K: Klinkenbuchse, 2:1 (Schnitt bei x = -55, Blick von links)
    s4 = 2.0
    jz = G.JACK[1]
    M4 = mapper(345, 196, -92, jz - 12, s4)
    sh.text(330, 150, "Detail K  2:1  Kopfhörerbuchse", 3.0, bold=True)

    def jack_solid(y, z):
        if abs(z - jz) < 3.1:
            return False
        if abs(z - jz) < 7 and y > -YI - 5:
            return False
        return True
    cell_section(sh, M4, [-D / 2, -YI - 5, -YI], [jz - 11, jz - 7, jz - 3.1, jz + 3.1, jz + 7, jz + 11], jack_solid)
    brk(sh, M4, -D / 2 - 1, -YI + 1, jz - 11)
    brk(sh, M4, -D / 2 - 1, -YI + 1, jz + 11)
    prect(sh, M4, -YI - 5, jz - 5.5, -YI + 11, jz + 5.5, GREY)
    prect(sh, M4, -D / 2 - 2.5, jz - 3, -YI - 5, jz + 3, METAL, "t")
    prect(sh, M4, -D / 2 - 2.2, jz - 4.5, -D / 2, jz + 4.5, "#a9adb2", "t")
    sh.text(*M4(-YI + 1, jz + 7.5), "Buchse (Schaltkontakt)", 2.3)
    sh.text(*M4(-YI + 1, jz - 9.5), "Ø14 × 5 von innen", 2.3)
    sh.text(*M4(-D / 2 - 3, jz - 9), "Mutter M6", 2.3, "end")
    sh.lines(362, 204, ["Restholz 4: M6-Gewinde", "+ Mutter reichen durch."], 2.3)
    return sh


def sheet_mount_back(panels, total):
    sh = Sheet(10, "einbau-rueck", "Einbau der Bauteile: Rückwand und Boden", "2:1 / 1:1", "Pos. 3, 5, 14")
    # ---- Schnitt G-G bei x = 50 (Rueckwand, USB-C und microSD), 2:1, Blick von links: y nach links = innen
    s = 2.0
    M = mapper(40, 222, 40, 0, s)        # y = 40 links, y wachsend nach rechts (aussen)
    sh.text(30, 24, "Schnitt G–G  2:1  (Rückwand bei x = 50, Blick von links)", 3.3, bold=True)
    yb = D / 2 - 3.0
    us, sd = (G.USB[1] - 3.75, G.USB[1] + 3.75), (G.SD[1] - 1.25, G.SD[1] + 1.25)
    up, sp = (G.USB[1] - 8, G.USB[1] + 8), (G.SD[1] - G.SD_POCKET[1] / 2, G.SD[1] + G.SD_POCKET[1] / 2)

    def back_solid(y, z):
        if us[0] < z < us[1] or sd[0] < z < sd[1]:
            return False
        if y < yb and (up[0] < z < up[1] or sp[0] < z < sp[1]):
            return False
        return True
    cell_section(sh, M, [YI, yb, D / 2], [0, 72] + list(us) + list(sd) + list(up) + list(sp), back_solid)
    brk(sh, M, YI - 1, D / 2 + 1, 72)
    # Boden
    cell_section(sh, M, [42, YI - BODEN_LUFT], [0, T], lambda y, z: True, "h135")
    brk(sh, M, 42, 42, 0)
    for top, sock, name, lenb in ((G.USB_BOARD_TOP, (7.4, 3.2), "USB-C", 15), (G.SD_BOARD_TOP, (14, 1.8), "microSD", 22.9)):
        zk = top - 1.6
        a, b = M(YI - G.KONSOLE[1], zk)
        c, d = M(YI, zk - T)
        sh.rect(a, b, c - a, d - b, "sec", fill="url(#h135)")
        prect(sh, M, yb - lenb, zk, yb, top, "#2f6b4a")
        prect(sh, M, yb - sock[0], top, yb, top + sock[1], METAL)
    # Stecker und Karte gestrichelt
    prect(sh, M, yb - 6.6, G.USB[1] - 1.2, D / 2 + 14, G.USB[1] + 1.2, "none", "h")
    prect(sh, M, yb, G.USB[1] - 3.2, D / 2 + 14, G.USB[1] + 3.2, "none", "h")
    prect(sh, M, yb - 13, G.SD[1] - 0.4, D / 2 + 0.6, G.SD[1] + 0.4, "none", "h")
    lx = 150
    label(sh, M, D / 2 - 1, 66, lx, 40, "Rückwand Pos. 3 (geschnitten)")
    label(sh, M, yb - 2, G.SD[1] + 1.4, lx, 50, "microSD-Breakout, Kartenschacht am Taschengrund")
    label(sh, M, YI - 6, G.SD_BOARD_TOP - 1.6 - 4, lx, 58, "Konsole Pos. 14, an die Rückwand geleimt")
    label(sh, M, yb - 10, G.SD_BOARD_TOP - 0.8, lx, 66, "2 × Schraube 2,5 × 10 oder 2-K-Kleber")
    label(sh, M, D / 2 + 2, G.SD[1], lx, 74, "Karte (gestrichelt) durch Schlitz 13 × 2,5")
    label(sh, M, yb - 3, G.USB[1] + 1.6, lx, 96, "USB-C-Breakout, Buchse stösst an den Taschengrund")
    label(sh, M, D / 2 + 6, G.USB[1] + 3.2, lx, 104, "Stecker: Kragen taucht in den Schlitz 13 × 7,5")
    label(sh, M, YI - 6, G.USB_BOARD_TOP - 1.6 - 4, lx, 112, "Konsole Pos. 14 (gleiches Teil)")
    label(sh, M, 50, 4, lx, 130, f"Boden Pos. 5 ({n(BODEN_LUFT)} Luft zur Wand)")
    # Masse
    a1, a2 = M(yb, G.USB_BOARD_TOP), M(yb, G.USB_BOARD_TOP - 1.6 - T)
    zk_u = G.USB_BOARD_TOP - 1.6
    p, q = M(YI - G.KONSOLE[1], zk_u), M(YI - G.KONSOLE[1], 0)
    sh.dim_v(p[1], p[0], q[1], q[0], p[0] - 6, n(zk_u), 2.4)
    zk_s = G.SD_BOARD_TOP - 1.6
    p, q = M(YI - G.KONSOLE[1], zk_s), M(YI - G.KONSOLE[1], 0)
    sh.dim_v(p[1], p[0], q[1], q[0], p[0] - 13, n(zk_s), 2.4)
    p, q = M(YI - G.KONSOLE[1], zk_s), M(YI, zk_s)
    sh.dim_h(p[0], p[1], q[0], q[1], p[1] - 9, n(G.KONSOLE[1]), 2.4)
    p, q = M(yb, 72), M(D / 2, 72)
    sh.dim_h(p[0], p[1], q[0], q[1], p[1] - 5, "3", 2.4)
    sh.text(*M(44, -6), "Masse ab Unterkante Gehäuse", 2.3)

    # ---- Detail H: Kippschalter 2:1 (bei x = -40)
    sz = G.SWITCH[1]
    M2 = mapper(258, 92, 58, sz - 12, 2.0)
    sh.text(250, 24, "Detail H  2:1  Ein/Aus-Kippschalter", 3.0, bold=True)

    def sw_solid(y, z):
        if abs(z - sz) < 3.25:
            return False
        if abs(z - sz) < 8 and y < D / 2 - 3:
            return False
        return True
    cell_section(sh, M2, [YI, D / 2 - 3, D / 2], [sz - 12, sz - 8, sz - 3.25, sz + 3.25, sz + 8, sz + 12], sw_solid)
    brk(sh, M2, YI - 1, D / 2 + 1, sz - 12)
    brk(sh, M2, YI - 1, D / 2 + 1, sz + 12)
    prect(sh, M2, D / 2 - 3 - 18, sz - 6.5, D / 2 - 3, sz + 6.5, GREY)
    prect(sh, M2, D / 2 - 3, sz - 3, D / 2 + 6, sz + 3, METAL, "t")
    prect(sh, M2, D / 2 + 1, sz - 4.8, D / 2 + 3.5, sz + 4.8, "#a9adb2", "t")
    prect(sh, M2, D / 2, sz - 6, D / 2 + 1, sz + 6, "#d0d0d0", "t")
    ppoly(sh, M2, [(D / 2 + 6, sz - 1.4), (D / 2 + 17, sz + 3), (D / 2 + 17, sz + 5.8), (D / 2 + 6, sz + 1.4)], METAL, "t")
    sh.text(*M2(60, sz + 9), "Ø16 × 6 von innen, Körper darin", 2.3)
    sh.text(*M2(D / 2 + 4, sz - 9), "Sicherungsscheibe + Mutter M6", 2.3)
    for xx in (-4, 0, 4):
        a, b = M2(D / 2 - 21, sz + xx)
        sh.line(a, b, a - 6, b, "t")
    sh.text(*M2(56, sz - 9), "Litzen zu J2", 2.3)

    # ---- Detail J: Platinenbolzen 2:1 und Akkuhalter 1:1
    M3 = mapper(262, 175, -10, 0, 2.0)
    sh.text(250, 112, "Detail J  2:1  Platinenbolzen", 3.0, bold=True)
    cell_section(sh, M3, [-10, -3.25, -1.7, 1.7, 3.25, 10], [0, 1.6, T],
                 lambda x, z: not (abs(x) < 1.7 or (abs(x) < 3.25 - (z / 1.6) * 1.55 and z < 1.6)), "h135")
    ppoly(sh, M3, [(-3.2, 0), (3.2, 0), (1.5, 1.7), (1.5, T + 7), (-1.5, T + 7), (-1.5, 1.7)], METAL, "t")
    prect(sh, M3, -2.75, T, 2.75, T + 10, "#d6b65a")
    prect(sh, M3, -9, T + 10, 9, T + 11.6, "#2f6b4a")
    prect(sh, M3, -1.5, T + 11.6, 1.5, T + 15.6, METAL, "t")
    prect(sh, M3, -2.75, T + 11.6, 2.75, T + 14.6, "#b0b0b0", "t")
    sh.text(*M3(4, T + 4), "Bolzen M3 × 10", 2.3)
    sh.text(*M3(10, T + 12), "Platine", 2.3)
    sh.text(*M3(4, T + 16.5), "M3 × 6", 2.3)
    sh.text(*M3(4, -3), "Senkschraube M3 × 12 von unten", 2.3)
    # Akkuhalter
    M4 = mapper(262, 238, -40, 0, 1.0)
    sh.text(250, 190, "Akkuhalter 1:1 (Schnitt quer zur Zelle)", 3.0, bold=True)
    cell_section(sh, M4, [-40, 40], [0, T], lambda x, z: True, "h135")
    brk(sh, M4, 0, T, -40, vertical=True)
    brk(sh, M4, 0, T, 40, vertical=True)
    ppoly(sh, M4, [(-15, T), (15, T), (15, T + 18), (13.5, T + 18), (13.5, T + 1.5), (-13.5, T + 1.5),
                   (-13.5, T + 18), (-15, T + 18)], "#2a2a2a", "t")
    sh.circle(*M4(0, T + 1.5 + 13), 13, "t", fill="#7fb7c0")
    screw_cs(sh, M4, T + 1.5, 0, 8, 2.5, -1, 4.5) if False else None
    for xx in (-8, 8):
        a, b = M4(xx, T + 1.5)
        c, d = M4(xx, T + 1.5 - 8)
        sh.poly([(a - 2.2, b), (a + 2.2, b), (a + 1.2, b + 1.2), (c + 1.2, d), (c - 1.2, d), (a - 1.2, b + 1.2)], "t", fill=METAL)
    cx, cy = M4(0, T + 14.5)
    sh.circle(cx, cy, 14.3, "h")
    sh.text(*M4(17, T + 22), "Kabelbinder am Pluspol (links neben der Halteplatte)", 2.3)
    sh.text(*M4(17, T + 3), "2 × Schraube 2,5 × 8 (6,5 im Holz)", 2.3)
    sh.text(*M4(17, T + 12), "Zelle 26650", 2.3)
    return sh


def sheet_helpers(total):
    sh = Sheet(11, "hilfsteile", "Hilfsteile und Befestigungsliste", "1:1", "Pos. 12–14")
    # Pos 12 Halteplatte
    hp, hh, hs = G.HP, G.HP_HOLE, G.HP_SCREW
    x0, y0 = 45.0, 40.0
    sh.text(30, 24, f"Pos. 12  Halteplatte Lautsprecher, 1 ×, Multiplex {n(T)}", 3.3, bold=True)
    sh.rect(x0, y0, hp, hp, "k")
    sh.line(x0, y0 + hp - G.HP_FASE, x0 + hp, y0 + hp - G.HP_FASE, "t")
    sh.text(x0 + hp / 2, y0 + hp - G.HP_FASE - 1, f"Fase {n(G.HP_FASE)}×45°", 2.2, "middle")
    cx, cy = x0 + hp / 2, y0 + hp / 2
    sh.circle(cx, cy, hh / 2, "k")
    sh.centermark(cx, cy, hh / 2)
    for sx in (-1, 1):
        for sy in (-1, 1):
            sh.circle(cx + sx * hs, cy + sy * hs, 1.75, "k")
            sh.circle(cx + sx * hs, cy + sy * hs, 3.5, "t")
    sh.dim_h(x0, y0 + hp, x0 + hp, y0 + hp, y0 + hp + 9, f"{n(hp)} ±0,5")
    sh.dim_v(y0, x0, y0 + hp, x0, x0 - 9, f"{n(hp)} ±0,5")
    sh.dim_h(cx - hs, cy + hs, cx + hs, cy + hs, y0 + hp + 4, f"{n(2 * hs)}", 2.4)
    sh.dim_v(cy - hs, cx + hs, cy + hs, cx + hs, x0 + hp + 5, f"{n(2 * hs)}", 2.4)
    sh.leader(cx + hh / 2 * 0.7, cy - hh / 2 * 0.7, x0 + hp + 4, y0 - 4, f"Ø{n(hh)} durch (Forstner/Lochsäge)", 2.4)
    sh.leader(cx + hs + 1.2, cy - hs - 1.2, x0 + hp + 10, y0 + 6, "4 × Ø3,5 durch, Senkung 90° Ø7", 2.4)
    sh.lines(x0 + hp + 14, y0 + 20, [
        "Senkungen auf der Seite, die NICHT an",
        "der Front liegt. Kanten gebrochen.",
        f"Unterkante innen (Seite der Senkungen): Fase {n(G.HP_FASE)} × 45°",
        "über die ganze Breite, sonst stösst die Zelle an.",
        "Platte nicht grösser machen.",
        "Bohrbild = Vorbohrungen der Front (Blatt 2):",
        "Platte auf die Front legen, durchbohren",
        "mit Ø2 und 6 tief (Tiefenstopp).",
    ], 2.4)
    # Pos 13 Moosgummi-Ring
    rx, ry = 70.0, 170.0
    sh.text(30, 135, f"Pos. 13  Moosgummi-Ring, 1 ×, {n(G.FOAM[2])} mm", 3.3, bold=True)
    sh.circle(rx, ry, G.FOAM[0] / 2, "k", fill="#d8d8d8")
    sh.circle(rx, ry, G.FOAM[1] / 2, "k", fill="#fff")
    sh.centermark(rx, ry, G.FOAM[0] / 2)
    sh.dim_h(rx - G.FOAM[0] / 2, ry, rx + G.FOAM[0] / 2, ry, ry + G.FOAM[0] / 2 + 8, f"Ø{n(G.FOAM[0])} −0,5", 2.6)
    sh.dim_h(rx - G.FOAM[1] / 2, ry, rx + G.FOAM[1] / 2, ry, ry + 4, f"Ø{n(G.FOAM[1])} +1", 2.4)
    sh.lines(rx + 40, ry - 20, [
        "Selbstklebend, auf die Halteplatte kleben",
        "(nicht auf LED-Ring/Lautsprecher).",
        "Mit Zirkelschneider oder Cutter ausschneiden.",
        "Drückt LED-Ring und Lautsprecherrand in die",
        "Tasche und dichtet den Lautsprecher ab",
        "(sonst klappert/scheppert es bei Bass).",
    ], 2.4)
    # Pos 14 Konsole
    kx, ky = 260.0, 50.0
    kw, kd = G.KONSOLE
    sh.text(225, 24, f"Pos. 14  Konsole für USB-C und microSD, 2 ×, Multiplex {n(T)}", 3.3, bold=True)
    sh.rect(kx, ky, kw, kd, "k")
    sh.dim_h(kx, ky + kd, kx + kw, ky + kd, ky + kd + 8, f"{n(kw)} ±0,5", 2.6)
    sh.dim_v(ky, kx, ky + kd, kx, kx - 7, f"{n(kd)} ±0,3", 2.6)
    sh.text(kx + kw / 2, ky - 2, "Leimfläche an Rückwand", 2.2, "middle", italic=True)
    sh.line(kx, ky - 0.6, kx + kw, ky - 0.6, "k")
    sh.rect(kx + kw + 16, ky, kd, T, "sec", fill="url(#h135)")
    sh.dim_v(ky, kx + kw + 16 + kd, ky + T, kx + kw + 16 + kd, kx + kw + 16 + kd + 6, f"{n(T)}", 2.4)
    sh.text(kx + kw + 16, ky - 2, "Seitenansicht", 2.2, italic=True)
    sh.lines(225, ky + kd + 18, [
        "Kanten gerade und rechtwinklig (Leimfläche!).",
        f"Oberkante USB-Konsole {n(G.USB_BOARD_TOP - 1.6)} mm, microSD-Konsole {n(G.SD_BOARD_TOP - 1.6)} mm über",
        "Unterkante Gehäuse (Blatt 10): Breakout auflegen, Buchse in die Tasche",
        "schieben, bis sie am Taschengrund anliegt, Konsole von unten anlegen,",
        "Lage anzeichnen, dann leimen (Zwinge durch die offene Bodenseite).",
        "Bohrungen für den Breakout nach Bauteil anzeichnen (Ø1,8 × 6).",
    ], 2.4)
    # Befestigungsliste
    rows = [
        ["Lautsprecher 50 mm", "Front innen", "Tasche Ø67 × 4,5, Moosgummi, Halteplatte", "4 × 3 × 16", "kein Heisskleber nötig"],
        ["LED-Ring 24 LED", "Front innen", "liegt mit Lautsprecher in der Tasche", "–", "LEDs zur Front, Kabel durchs Mittelloch"],
        ["Arcade-Taster (3)", "Deckel", "Ø24 durch, Mutter in Ansenkung Ø34 × 3", "Mutter", "Mikroschalter vor dem Einbau aufklipsen"],
        ["Drehgeber EC11", "Deckel", "Körper in Ø20 × 6, Mutter M7 aussen", "Mutter", "Verdrehnase abkneifen"],
        ["Drehknopf Ø30", "Achse", "Madenschraube auf die D-Fläche", "Madenschr.", "darf nicht abziehbar sein (EN 71-1)"],
        ["PN5180", "Deckel innen", "Distanzhülse 10, Schraube durch Modul", "4 × 2,5 × 18", "Vorbohrung Ø1,8 × 7"],
        ["Klinkenbuchse", "Front", "Ø6,2 durch, Ø14 × 5 innen, Mutter aussen", "Mutter M6", "Schaltkontakt prüfen"],
        ["USB-C-Breakout", "Rückwand", "Konsole Pos. 14, Buchse am Taschengrund", "2 × 2,5 × 10", "oder 2-K-Epoxid"],
        ["microSD-Breakout", "Rückwand", "Konsole Pos. 14, Schacht am Taschengrund", "2 × 2,5 × 10", "Adafruit #4682"],
        ["Kippschalter", "Rückwand", "Ø6,5 durch, Ø16 × 6 innen, Mutter aussen", "Mutter M6", "Sicherungsscheibe"],
        ["Trägerplatine", "Boden", "4 Bolzen M3 × 10", "M3 × 12 / M3 × 6", "vor dem Einsetzen des Bodens"],
        ["Akkuhalter 26650", "Boden", "2 Schrauben + Kabelbinder", "2 × 2,5 × 8", "Sicherung direkt am Plus"],
        ["Kabel", "innen", "Kabelbinder auf Klebesockel", "–", "Abstand zum PN5180 halten"],
    ]
    sh.table(225, 130, [30, 22, 62, 26, 45], ["Bauteil", "Ort", "Befestigung", "Schrauben", "Hinweis"], rows,
             size=2.2, rh=4.3, title="Befestigungsliste")
    sh.lines(225, 196 + 4.3 * 2, [
        "Einbaureihenfolge: Deckelteile (Taster, Drehgeber, PN5180) und Front",
        "(Lautsprecher, LED-Ring, Klinke) von der offenen Bodenseite her; dann Rückwand,",
        "Platine auf dem Boden vorverdrahten, Stecker anschliessen, Boden einschrauben.",
    ], 2.3)
    return sh


# ---------------------------------------------------------------- Ausgabe
def main():
    panels = {p.key: p for p in G.build_panels()}
    total = 11
    sheets = [
        sheet_overview(panels, total),
        sheet_wall(panels["front"], 2, 2, total),
        sheet_wall(panels["rueck"], 3, 3, total),
        sheet_sides(total),
        sheet_top(panels["deckel"], total),
        sheet_bottom(panels["boden"], total),
        sheet_tolerances(panels, total),
        sheet_assembly(total),
        sheet_mount_front(panels, total),
        sheet_mount_back(panels, total),
        sheet_helpers(total),
    ]
    os.makedirs(OUT, exist_ok=True)
    pages = []
    for sh in sheets:
        svg = sh.svg(total)
        name = f"blatt-{sh.nr:02d}-{sh.key}.svg"
        with open(os.path.join(OUT, name), "w", encoding="utf-8", newline="\n") as fh:
            fh.write(svg)
        pages.append(svg.split("\n", 1)[1].rsplit("</svg>", 1)[0])
    html = ['<!DOCTYPE html><html lang="de-CH"><head><meta charset="utf-8">',
            "<title>Musikbox Gehäuse – Fertigungszeichnung</title>",
            "<style>@page{size:420mm 297mm;margin:0}html,body{margin:0;background:#888}"
            "svg.page{display:block;width:420mm;height:297mm;margin:0 auto 8mm;background:#fff;page-break-after:always}"
            "@media print{body{background:none}svg.page{margin:0}}</style></head><body>"]
    for sh in sheets:
        svg = sh.svg(total).replace("<svg ", '<svg class="page" ', 1)
        html.append(svg)
    html.append("</body></html>")
    with open(os.path.join(OUT, "fertigungszeichnung.html"), "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(html))
    print(f"{len(sheets)} Blätter nach {os.path.relpath(OUT, HERE)}/")


if __name__ == "__main__":
    main()

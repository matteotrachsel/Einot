#!/usr/bin/env python3
"""Prueft den Bestueckungsdruck wie der DFM-Check von JLCPCB (mit KiCads Python ausfuehren).

  - Linien- und Textstrichstaerke >= SILK_MIN_W
  - Abstand Bestueckungsdruck -> Bohrung (Pads, Vias, Befestigungsloecher) >= HOLE_CLEAR
  - Abstand Bestueckungsdruck -> freiliegendes Kupfer (Pads) >= PAD_CLEAR

Aufruf:  python check_silk.py [platine.kicad_pcb]
Rueckgabe 1, wenn etwas zu nah oder zu duenn ist.
"""
import os
import sys

import pcbnew

SILK_MIN_W = 0.2
HOLE_CLEAR = 0.3
PAD_CLEAR = 0.2

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT = os.path.join(HERE, "..", "kicad", "musikbox-traeger.kicad_pcb")


def mm(v):
    return pcbnew.FromMM(v)


def silk_items(board):
    """(Beschreibung, Objekt) fuer alle sichtbaren Elemente auf F/B.SilkS."""
    silk = (pcbnew.F_SilkS, pcbnew.B_SilkS)
    for d in board.GetDrawings():
        if d.GetLayer() in silk:
            yield "Platine", d
    for fp in board.GetFootprints():
        for item in fp.GraphicalItems():
            if item.GetLayer() in silk:
                yield fp.GetReference(), item
        for fld in fp.GetFields():
            if fld.GetLayer() in silk and fld.IsVisible():
                yield fp.GetReference(), fld


def describe(owner, item):
    if isinstance(item, pcbnew.PCB_TEXT) or isinstance(item, pcbnew.PCB_FIELD):
        return f"{owner}: Text '{item.GetShownText(False)}'"
    return f"{owner}: {item.GetFriendlyName()}"


def width_of(item):
    if isinstance(item, (pcbnew.PCB_TEXT, pcbnew.PCB_FIELD)):
        return item.GetTextThickness()
    return item.GetWidth()


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else DEFAULT
    board = pcbnew.LoadBoard(path)
    holes, pads = [], []
    for t in board.GetTracks():
        if t.GetClass() == "PCB_VIA":
            holes.append((f"Via {t.GetNetname()}", t.GetEffectiveHoleShape()))
    for pad in board.GetPads():
        name = f"Pad {pad.GetParentFootprint().GetReference()}-{pad.GetNumber()}"
        if pad.HasHole():
            holes.append((name, pad.GetEffectiveHoleShape()))
        for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
            if pad.IsOnLayer(layer):
                pads.append((name, layer, pad.GetEffectiveShape(layer)))

    thin, near_hole, near_pad = [], [], []
    for owner, item in silk_items(board):
        what = describe(owner, item)
        if width_of(item) < mm(SILK_MIN_W) - 1:
            thin.append(f"{what} ({pcbnew.ToMM(width_of(item)):.2f} mm)")
        layer = item.GetLayer()
        shape = item.GetEffectiveShape(layer)
        cu = pcbnew.F_Cu if layer == pcbnew.F_SilkS else pcbnew.B_Cu
        for name, h in holes:
            if shape.Collide(h, mm(HOLE_CLEAR)):
                near_hole.append(f"{what} -> {name}")
        for name, pl, p in pads:
            if pl == cu and shape.Collide(p, mm(PAD_CLEAR)):
                near_pad.append(f"{what} -> {name}")

    for title, rows in ((f"Strich < {SILK_MIN_W} mm", thin),
                        (f"Abstand zu Bohrung < {HOLE_CLEAR} mm", near_hole),
                        (f"Abstand zu Pad < {PAD_CLEAR} mm", near_pad)):
        print(f"{title}: {len(rows)}")
        for r in sorted(set(rows)):
            print("   ", r)
    sys.exit(1 if thin or near_hole or near_pad else 0)


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Erzeugt Schaltplan, Symbolbibliothek und Projektdatei der Musikbox-Traegerplatine.

Quelle sind PARTS und NETS aus gen_netlist.py. Jeder Pin bekommt ein kurzes Leitungs-
stueck mit einem Label (Netzname); offene Pins bekommen ein No-Connect-Kreuz.
Die Symbol-UUIDs sind dieselben wie in der Netzliste und auf der Platine, damit
KiCad Schaltplan und Platine einander zuordnet.

Ausgabe in hardware/kicad/:
  Musikbox.kicad_sym, sym-lib-table, musikbox-traeger.kicad_sch, musikbox-traeger.kicad_pro

Aufruf: python3 hardware/tools/gen_kicad.py
"""
import json
import math
import os
import uuid

import gen_netlist as G

PROJECT = "musikbox-traeger"
KICAD = G.KICAD
NS = G.NS
ROOT_UUID = str(uuid.uuid5(NS, "root-sheet"))
GRID = 2.54
FONT = "(effects (font (size 1.27 1.27)))"


def uid(*parts):
    return str(uuid.uuid5(NS, "/".join(str(p) for p in parts)))


def q(s):
    return '"' + str(s).replace('\\', '\\\\').replace('"', '\\"') + '"'


def f(v):
    s = f"{v:.4f}".rstrip("0").rstrip(".")
    return "0" if s in ("-0", "") else s


# ---------------------------------------------------------------------------
# Symbole: Name -> (Pins links, Pins rechts); ein Pin = (Nummer, Name)
# ---------------------------------------------------------------------------
def devkit_name(n):
    return f"IO{n}" if n.isdigit() else n


SYMBOLS = {
    "ESP32-S3-DevKitC-1": ([(str(i + 1), devkit_name(n)) for i, n in enumerate(G.DEVKIT_J1)],
                           [(str(i + 23), devkit_name(n)) for i, n in enumerate(G.DEVKIT_J3)]),
    "ESP32-DevKitC": ([(str(i + 1), devkit_name(n)) for i, n in enumerate(G.DEVKIT32_L)],
                      [(str(i + 1 + len(G.DEVKIT32_L)), devkit_name(n.rstrip("23") if n.startswith("GND") else n))
                       for i, n in enumerate(G.DEVKIT32_R)]),
    "Pololu_S7V8F3": ([("1", "SHDN"), ("2", "VIN"), ("3", "GND"), ("4", "VOUT")], []),
    "Pololu_U1V11F5": ([("1", "SHDN"), ("2", "VIN"), ("3", "GND"), ("4", "VOUT")], []),
    "MAX98357A_Breakout": ([("1", "LRC"), ("2", "BCLK"), ("3", "DIN"), ("4", "GAIN"), ("5", "SD"),
                            ("6", "GND"), ("7", "VIN")], []),
    "74AHCT125": ([("1", "~{1OE}"), ("2", "1A"), ("3", "1Y"), ("4", "~{2OE}"), ("5", "2A"), ("6", "2Y"),
                   ("7", "GND")],
                  [("14", "VCC"), ("13", "~{4OE}"), ("12", "4A"), ("11", "4Y"), ("10", "~{3OE}"), ("9", "3A"),
                   ("8", "3Y")]),
    "Conn_AKKU": ([("1", "P+"), ("2", "P-")], []),
    "Conn_SCHALTER": ([("1", "AKKU"), ("2", "VSYS")], []),
    "Conn_RFID": ([("1", "5V"), ("2", "GND"), ("3", "3V3"), ("4", "GND"), ("5", "SCK"), ("6", "MOSI"),
                   ("7", "MISO"), ("8", "NSS"), ("9", "BUSY"), ("10", "RST")], []),
    "Conn_SD": ([("1", "3V3"), ("2", "GND"), ("3", "CLK"), ("4", "CMD"), ("5", "D0")], []),
    "Conn_LED": ([("1", "5V"), ("2", "DIN"), ("3", "GND")], []),
    "Conn_TASTEN": ([("1", "PLAY"), ("2", "NEXT"), ("3", "PREV"), ("4", "GND")], []),
    "Conn_DREHGEBER": ([("1", "A"), ("2", "C"), ("3", "B")], []),
    "Modul_PCM5102": ([("1", "VIN"), ("2", "GND"), ("3", "LCK"), ("4", "DIN"), ("5", "BCK"), ("6", "SCK")],
                      [("7", "L"), ("8", "AGND"), ("9", "R")]),
    "Modul_TP5000": ([("1", "IN+"), ("2", "IN-")], [("3", "B+"), ("4", "B-")]),
    "Modul_Schutz_1S": ([("1", "B+"), ("2", "B-")], [("3", "P+"), ("4", "P-")]),
    "Conn_USB5V": ([("1", "VBUS"), ("2", "GND")], []),
    "Conn_KLINKE": ([("1", "L"), ("2", "R"), ("3", "GND"), ("4", "DET")], []),
    "Jumper_2": ([("1", "1"), ("2", "2")], []),
    "Conn_PROG": ([("1", "EN"), ("3", "TXD0"), ("5", "RXD0")], [("2", "VDD"), ("4", "GND"), ("6", "IO0")]),
    "Conn_SIGNALE": ([("1", "BCLK"), ("2", "LRCK"), ("3", "DOUT"), ("4", "BT_TX"), ("5", "BT_RX"), ("6", "HP_DET"),
                      ("7", "AMP_EN"), ("8", "GND")], []),
    "TestPoint": ([("1", "TP")], []),
    "MountingHole": ([("1", "1")], []),
}
TWO_PIN = {"R", "C", "CP"}

SYMBOL_OF = {
    "U1": "ESP32-S3-DevKitC-1", "U2": "Pololu_S7V8F3", "U3": "Pololu_U1V11F5", "U4": "MAX98357A_Breakout",
    "U5": "74AHCT125", "J1": "Conn_AKKU", "J2": "Conn_SCHALTER", "J3": "Conn_RFID", "J4": "Conn_SD",
    "J5": "Conn_LED", "J6": "Conn_TASTEN", "J7": "Conn_DREHGEBER", "U6": "ESP32-DevKitC",
    "J8": "Conn_KLINKE", "J9": "Conn_USB5V", "U7": "Modul_TP5000", "U8": "Modul_Schutz_1S", "U9": "Modul_PCM5102",
    "JP1": "Jumper_2", "JP2": "Jumper_2", "JP3": "Jumper_2",
    "J10": "Conn_PROG", "J11": "Conn_PROG", "J12": "Conn_SIGNALE",
}


def symbol_for(ref, value):
    if ref in SYMBOL_OF:
        return SYMBOL_OF[ref]
    if ref.startswith("TP"):
        return "TestPoint"
    if ref.startswith("H"):
        return "MountingHole"
    if ref.startswith("R"):
        return "R"
    if ref.startswith("C"):
        return "CP" if "u 10V" in value else "C"
    raise KeyError(ref)


def box_geometry(name):
    left, right = SYMBOLS[name]
    n = max(len(left), len(right), 1)
    longest = max([len(p[1]) for p in left + right] + [3])
    hw = max(5.08, math.ceil((longest * 0.85 + 2.0) / GRID) * GRID)
    if left and right:
        hw = max(hw, 7.62)
    top = math.ceil(((n - 1) * GRID / 2 + GRID) / 1.27) * 1.27
    return left, right, hw, top


def pin_positions(name):
    """Pin-Endpunkte in Symbolkoordinaten (Y nach oben) mit Seite."""
    if name in TWO_PIN:
        return {"1": (-3.81, 0.0, "L"), "2": (3.81, 0.0, "R")}
    left, right, hw, top = box_geometry(name)
    pos = {}
    for side, pins, x in (("L", left, -(hw + GRID)), ("R", right, hw + GRID)):
        n = len(pins)
        for i, (num, _) in enumerate(pins):
            y = ((n - 1) / 2 - i) * GRID
            y = round(y / 1.27) * 1.27
            pos[num] = (x, y, side)
    return pos


def prop(key, val, x, y, hide=False, angle=0, justify=None):
    j = f" (justify {justify})" if justify else ""
    h = " (hide yes)" if hide else ""
    return f'(property {q(key)} {q(val)} (at {f(x)} {f(y)} {angle}) (effects (font (size 1.27 1.27)){j}{h}))'


def symbol_def(name, prefix=""):
    full = prefix + name
    out = []
    if name in TWO_PIN:
        ref = {"R": "R", "C": "C", "CP": "C"}[name]
        out.append(f'(symbol {q(full)} (pin_numbers (hide yes)) (pin_names (offset 0) (hide yes)) '
                   '(exclude_from_sim no) (in_bom yes) (on_board yes)')
        out.append(prop("Reference", ref, 0, 2.032))
        out.append(prop("Value", name, 0, -2.032))
        out.append(prop("Footprint", "", 0, 0, hide=True))
        out.append(prop("Datasheet", "~", 0, 0, hide=True))
        out.append(prop("Description", {"R": "Widerstand", "C": "Kondensator", "CP": "Elko"}[name], 0, 0, hide=True))
        g = []
        if name == "R":
            g.append('(rectangle (start -1.524 0.762) (end 1.524 -0.762) (stroke (width 0.254) (type default)) (fill (type none)))')
            inner = 1.524
        else:
            g.append('(polyline (pts (xy -0.508 1.27) (xy -0.508 -1.27)) (stroke (width 0.3048) (type default)) (fill (type none)))')
            if name == "CP":
                g.append('(arc (start 0.762 1.27) (mid 0.4 0) (end 0.762 -1.27) (stroke (width 0.3048) (type default)) (fill (type none)))')
                g.append('(polyline (pts (xy -1.778 1.524) (xy -1.016 1.524)) (stroke (width 0.1524) (type default)) (fill (type none)))')
                g.append('(polyline (pts (xy -1.397 1.905) (xy -1.397 1.143)) (stroke (width 0.1524) (type default)) (fill (type none)))')
            else:
                g.append('(polyline (pts (xy 0.508 1.27) (xy 0.508 -1.27)) (stroke (width 0.3048) (type default)) (fill (type none)))')
            inner = 0.508
        out.append(f'(symbol {q(name + "_0_1")} ' + " ".join(g) + ')')
        ln = 3.81 - inner
        out.append(f'(symbol {q(name + "_1_1")} '
                   f'(pin passive line (at -3.81 0 0) (length {f(ln)}) (name "~" {FONT}) (number "1" {FONT})) '
                   f'(pin passive line (at 3.81 0 180) (length {f(ln)}) (name "~" {FONT}) (number "2" {FONT})))')
        out.append('(embedded_fonts no))')
        return " ".join(out)

    left, right, hw, top = box_geometry(name)
    refp = {"TestPoint": "TP", "MountingHole": "H", "Jumper_2": "JP"}.get(name, "U" if not name.startswith("Conn") else "J")
    out.append(f'(symbol {q(full)} (pin_names (offset 1.016)) (exclude_from_sim no) (in_bom yes) (on_board yes)')
    out.append(prop("Reference", refp, 0, top + 1.27))
    out.append(prop("Value", name, 0, -top - 1.27))
    out.append(prop("Footprint", "", 0, 0, hide=True))
    out.append(prop("Datasheet", "~", 0, 0, hide=True))
    out.append(prop("Description", name.replace("_", " "), 0, 0, hide=True))
    out.append(f'(symbol {q(name + "_0_1")} (rectangle (start {f(-hw)} {f(top)}) (end {f(hw)} {f(-top)}) '
               '(stroke (width 0.254) (type default)) (fill (type background))))')
    pins = []
    pos = pin_positions(name)
    names = dict(left + right)
    for num, (x, y, side) in pos.items():
        ang = 0 if side == "L" else 180
        pins.append(f'(pin passive line (at {f(x)} {f(y)} {ang}) (length 2.54) (name {q(names[num])} {FONT}) (number {q(num)} {FONT}))')
    out.append(f'(symbol {q(name + "_1_1")} ' + " ".join(pins) + ')')
    out.append('(embedded_fonts no))')
    return " ".join(out)


def used_symbols():
    names = []
    for ref, val, *_ in G.PARTS:
        s = symbol_for(ref, val)
        if s not in names:
            names.append(s)
    return names


def write_symbol_lib(path):
    body = "\n  ".join(symbol_def(n) for n in used_symbols())
    with open(path, "w", encoding="utf-8") as fh:
        fh.write('(kicad_symbol_lib (version 20241209) (generator "gen_kicad.py") (generator_version "9.0")\n  '
                 + body + "\n)\n")


# ---------------------------------------------------------------------------
# Schaltplan
# ---------------------------------------------------------------------------
GROUPS = [
    ("Akku und Laden", ["J1", "U8", "J9", "U7"]),
    ("Stromversorgung", ["J2", "C1", "C2", "TP1", "U2", "C5", "C6", "TP2", "U3", "R3", "C3", "C4", "TP3", "TP4"]),
    ("Mikrocontroller", ["U1"]),
    ("Audio", ["U4", "JP2", "R15", "R16", "R17", "R18", "C16"]),
    ("Bluetooth-Kopfhoerer", ["U6", "C13", "JP3", "R20", "R21", "R22"]),
    ("Debug", ["J10", "J11", "J12"]),
    ("Kopfhoererbuchse 3,5 mm", ["U9", "C14", "R13", "R14", "R19", "J8"]),
    ("RFID und Speicherkarte", ["J3", "JP1", "C18", "J4", "C15", "C17", "R5", "R6", "R7"]),
    ("Bedienung und Akku-Messung", ["J6", "R8", "R9", "R10", "C8", "C9", "C10", "J7", "R11", "R12", "C11", "C12",
                                    "R1", "R2", "C7"]),
    ("LED-Ring", ["U5", "R4", "J5"]),
    ("Mechanik", ["H1", "H2", "H3", "H4"]),
]


def snap(v, g=GRID):
    return round(v / g) * g


def build_schematic(path):
    parts = {p[0]: p for p in G.PARTS}
    used = G.check()
    net_of = {k: v for k, v in used.items()}
    unconnected = G.UNCONNECTED
    grouped = [r for _, refs in GROUPS for r in refs]
    assert sorted(grouped) == sorted(parts), set(parts) ^ set(grouped)

    items = []
    lib = "\n    ".join(symbol_def(n, "Musikbox:") for n in used_symbols())

    # Platzierung: Spalten von oben nach unten fuellen
    col_x, col_w, y_top, y_max = 30.48, 96.52, 30.48, 270.0
    x, y = col_x, y_top
    headings = []
    for title, refs in GROUPS:
        heights = []
        for ref in refs:
            name = symbol_for(ref, parts[ref][1])
            if name in TWO_PIN:
                h = 5.08
            else:
                _, _, _, top = box_geometry(name)
                h = 2 * top + 5.08
            heights.append(h)
        block = 7.62 + sum(heights) + 2.54 * len(refs)
        if y + min(block, 80) > y_max and y > y_top:
            x, y = x + col_w, y_top
        headings.append((title, x - 10.16, y))
        y += 7.62
        for ref, h in zip(refs, heights):
            if y + h > y_max:
                x, y = x + col_w, y_top
            name = symbol_for(ref, parts[ref][1])
            sx = snap(x + 25.4)
            sy = snap(y + h / 2)
            place_symbol(items, ref, parts[ref], name, sx, sy, net_of, unconnected)
            y += h + 2.54
        y += 5.08

    for title, hx, hy in headings:
        items.append(f'(text {q(title)} (exclude_from_sim no) (at {f(hx)} {f(hy + 2.54)} 0) '
                     f'(effects (font (size 2.54 2.54) (thickness 0.508) (bold yes)) (justify left bottom)) (uuid {q(uid("h", title))}))')

    note = ("Musikbox Traegerplatine. Quelle: hardware/tools/gen_netlist.py (Netze) und gen_kicad.py (dieses Blatt). "
            "Aenderungen dort machen und neu erzeugen. Pinfolge von U2, U3, U4, U6 vor dem Bestellen am Modul pruefen.")
    items.append(f'(text {q(note)} (exclude_from_sim no) (at 30.48 285.75 0) '
                 f'(effects (font (size 1.524 1.524)) (justify left bottom)) (uuid {q(uid("note"))}))')

    out = [f'(kicad_sch (version 20250114) (generator "eeschema") (generator_version "9.0")',
           f'  (uuid {q(ROOT_UUID)})',
           '  (paper "A3")',
           '  (title_block (title "Musikbox Traegerplatine") (rev "1.0") (company "Einot") '
           '(comment 1 "Module: ESP32-S3-DevKitC-1, ESP32-DevKitC V4, Pololu S7V8F3 / U1V11F5, MAX98357A"))',
           f'  (lib_symbols\n    {lib}\n  )']
    out += ["  " + it for it in items]
    out += ['  (sheet_instances (path "/" (page "1")))', '  (embedded_fonts no)', ')']
    with open(path, "w", encoding="utf-8") as fh:
        fh.write("\n".join(out) + "\n")


def place_symbol(items, ref, part, name, sx, sy, net_of, unconnected):
    _, val, fp, descr, note = part
    su = str(uuid.uuid5(NS, ref))
    if name in TWO_PIN:
        top = 0.0
        refpos, valpos = (sx, sy - 2.032), (sx, sy + 2.032)
    else:
        _, _, _, top = box_geometry(name)
        refpos, valpos = (sx, sy - top - 1.27), (sx, sy + top + 1.27)
    pins = pin_positions(name)
    pin_s = " ".join(f'(pin {q(n)} (uuid {q(uid(ref, "pin", n))}))' for n in pins)
    items.append(
        f'(symbol (lib_id {q("Musikbox:" + name)}) (at {f(sx)} {f(sy)} 0) (unit 1) (exclude_from_sim no) '
        f'(in_bom {"no" if ref.startswith(("H", "TP")) else "yes"}) (on_board yes) (dnp no) (uuid {q(su)}) '
        + prop("Reference", ref, *refpos) + " "
        + prop("Value", val, *valpos) + " "
        + prop("Footprint", fp, sx, sy, hide=True) + " "
        + prop("Datasheet", "~", sx, sy, hide=True) + " "
        + prop("Description", descr, sx, sy, hide=True) + " "
        + prop("Bezug", note, sx, sy, hide=True) + " "
        + pin_s + " "
        + f'(instances (project {q(PROJECT)} (path {q("/" + ROOT_UUID)} (reference {q(ref)}) (unit 1)))))')
    for num, (px, py, side) in pins.items():
        ax, ay = sx + px, sy - py
        key = (ref, num)
        if key in net_of:
            net = net_of[key]
            dx = -GRID if side == "L" else GRID
            items.append(f'(wire (pts (xy {f(ax)} {f(ay)}) (xy {f(ax + dx)} {f(ay)})) '
                         f'(stroke (width 0) (type default)) (uuid {q(uid(ref, num, "w"))}))')
            if side == "L":
                eff = '(effects (font (size 1.27 1.27)) (justify right bottom))'
                ang = 180
            else:
                eff = '(effects (font (size 1.27 1.27)) (justify left bottom))'
                ang = 0
            # Globale Labels: Netznamen ohne "/"-Praefix, passend zu den Netzen der Platine
            items.append(f'(global_label {q(net)} (shape passive) (at {f(ax + dx)} {f(ay)} {ang}) '
                         f'(fields_autoplaced yes) {eff} (uuid {q(uid(ref, num, "l"))}) '
                         f'(property "Intersheetrefs" "${{INTERSHEET_REFS}}" (at {f(ax + dx)} {f(ay)} 0) '
                         '(effects (font (size 1.27 1.27)) (hide yes))))')
        elif key in unconnected:
            items.append(f'(no_connect (at {f(ax)} {f(ay)}) (uuid {q(uid(ref, num, "nc"))}))')
        else:
            raise AssertionError(f"{ref}.{num} weder Netz noch offen")


# ---------------------------------------------------------------------------
# Projektdatei mit Netzklassen und Regeln fuer guenstige Leiterplattenhersteller
# ---------------------------------------------------------------------------
POWER_NETS = ["GND", "+3V3", "+3V3_RFID"]
# Hauptstrompfade Akku -> Verstaerker/LED-Ring/5-V-Wandler: breiter
TRUNK_NETS = ["VSYS", "VBAT_IN", "+5V_SW", "BAT_P", "BAT_N", "USB_5V"]


def netclass(name, track, clearance, prio):
    return {"name": name, "bus_width": 12, "clearance": clearance, "diff_pair_gap": 0.25,
            "diff_pair_via_gap": 0.25, "diff_pair_width": 0.2, "line_style": 0, "microvia_diameter": 0.3,
            "microvia_drill": 0.1, "pcb_color": "rgba(0, 0, 0, 0.000)", "priority": prio,
            "schematic_color": "rgba(0, 0, 0, 0.000)", "track_width": track, "via_diameter": 0.8,
            "via_drill": 0.4, "wire_width": 6}  # einheitliche Vias 0,4/0,8 mm (Fertigungsreserve)


def write_project(path):
    pro = {
        "board": {
            "3dviewports": [],
            "design_settings": {
                "defaults": {"board_outline_line_width": 0.1, "copper_line_width": 0.2, "copper_text_size_h": 1.5,
                             "copper_text_size_v": 1.5, "copper_text_thickness": 0.3, "silk_line_width": 0.2,
                             "silk_text_size_h": 1.0, "silk_text_size_v": 1.0, "silk_text_thickness": 0.2},
                "rules": {"min_clearance": 0.2, "min_connection": 0.2, "min_copper_edge_clearance": 0.3,
                          "min_hole_clearance": 0.25, "min_hole_to_hole": 0.5, "min_microvia_diameter": 0.2,
                          "min_microvia_drill": 0.1, "min_resolved_spokes": 1, "min_silk_clearance": 0.0,
                          "min_text_height": 1.0, "min_text_thickness": 0.2, "min_through_hole_diameter": 0.3,
                          "min_track_width": 0.2, "min_via_annular_width": 0.13, "min_via_diameter": 0.6,
                          "solder_mask_to_copper_clearance": 0.0, "use_height_for_length_calcs": True},
                # build_pcb.py kuerzt den Bestueckungsdruck der Footprints an Pads/Vias (JLCPCB-DFM) und
                # verbreitert ihn auf 0,2 mm: Abweichung von der Bibliothek ist gewollt
                "rule_severities": {"lib_footprint_mismatch": "ignore"},
                "track_widths": [0.0, 0.3, 0.5, 0.8, 1.2, 1.5],
                "via_dimensions": [{"diameter": 0.0, "drill": 0.0}, {"diameter": 0.8, "drill": 0.4}],
            },
            "layer_presets": [], "viewports": [],
        },
        "boards": [],
        "libraries": {"pinned_footprint_libs": [], "pinned_symbol_libs": []},
        "meta": {"filename": f"{PROJECT}.kicad_pro", "version": 3},
        "net_settings": {
            "classes": [netclass("Default", 0.3, 0.2, 2147483647), netclass("Power", 0.8, 0.25, 1),
                        netclass("PowerTrunk", 1.2, 0.25, 0)],
            "meta": {"version": 4},
            "net_colors": None,
            "netclass_assignments": None,
            "netclass_patterns": [{"netclass": "Power", "pattern": n} for n in POWER_NETS]
            + [{"netclass": "PowerTrunk", "pattern": n} for n in TRUNK_NETS],
        },
        "pcbnew": {"last_paths": {"gencad": "", "idf": "", "netlist": "", "plot": "gerber/", "pos_files": "",
                                  "specctra_dsn": "", "step": "", "svg": "", "vrml": ""}, "page_layout_descr_file": ""},
        "schematic": {"legacy_lib_dir": "", "legacy_lib_list": []},
        "sheets": [[ROOT_UUID, "Root"]],
        "text_variables": {},
    }
    with open(path, "w", encoding="utf-8") as fh:
        json.dump(pro, fh, indent=2)
        fh.write("\n")


if __name__ == "__main__":
    os.makedirs(KICAD, exist_ok=True)
    write_symbol_lib(os.path.join(KICAD, "Musikbox.kicad_sym"))
    with open(os.path.join(KICAD, "sym-lib-table"), "w") as fh:
        fh.write('(sym_lib_table\n  (version 7)\n  (lib (name "Musikbox")(type "KiCad")(uri "${KIPRJMOD}/Musikbox.kicad_sym")(options "")(descr "Musikbox-Symbole"))\n)\n')
    build_schematic(os.path.join(KICAD, f"{PROJECT}.kicad_sch"))
    write_project(os.path.join(KICAD, f"{PROJECT}.kicad_pro"))
    print("Schaltplan, Symbole und Projekt geschrieben")

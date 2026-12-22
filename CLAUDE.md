# Einot – Musikbox (open-source Toniebox alternative)

Owner: Matteo. Kids' audio box for his son: put an RFID figure on the box and it plays an
audiobook, music from SD, an internet stream or Spotify. Docs, comments and UI texts are in
German (Swiss spelling: "ss", never "ß"); the user writes German or English.

## Repository layout

| Path | What |
|---|---|
| `main/` | ESP32-S3 firmware (ESP-IDF >= 5.3, built with 6.1.1, C++20). Pin defaults in `main/Kconfig.projbuild` |
| `components/spotify_receiver/` | Spotify Connect behind an interface; cspot adapter + stub |
| `bt_bridge/` | firmware for the classic ESP32 co-processor (A2DP source for Bluetooth headphones), target esp32 |
| `sim/` | PC simulation of the unmodified firmware (shims for ESP-IDF, browser panel on :8081) |
| `test/host/test_util.cpp` | host tests for `main/util.cpp` (61 tests) |
| `hardware/` | carrier PCB for modules: KiCad project, generators, BOM, wiring |
| `hardware/gehaeuse/` | wooden enclosure 170x170x140, 9 mm birch plywood, rabbeted front/back corners: `gen_gehaeuse.py` -> 3D viewer HTML, OpenSCAD, cut list, 1:1 drill templates; `gen_zeichnung.py` -> manufacturing drawings (8 A3 sheets, tolerances, assembly) |
| `docs/` | tag file example |

Build/test commands:
- Firmware: `idf.py set-target esp32s3 && idf.py build` (cspot as submodule, see `third_party/README.md`).
  On this PC: ESP-IDF v6.1.1 via EIM at `C:\esp\v6.1.1\esp-idf`; activate in **PowerShell** with
  `. C:\Espressif\tools\Microsoft.v6.1.1.PowerShell_profile.ps1` (idf.py refuses Git Bash/MSYS). First full build ~10 min.
  IDF 6 notes: cJSON comes from the registry (`espressif/cjson`, rule in `main/idf_component.yml`), led_strip 3.x,
  mbedTLS 4 has no `mbedtls/sha256.h` (PSA fallback in `spotify_auth.cpp`), `-Werror=missing-field-initializers`.
- Host tests: `g++ -std=c++20 -Imain test/host/test_util.cpp main/util.cpp -o /tmp/tu && /tmp/tu` (120 checks)
- BT co-processor: `cd bt_bridge && idf.py set-target esp32 && idf.py build flash` (not yet built/tested on hardware)
- Enclosure / full BOM: `python hardware/gehaeuse/gen_gehaeuse.py` then `gen_zeichnung.py` (PDF via browser print of `zeichnungen/fertigungszeichnung.html`), `python hardware/tools/gen_bom.py` (reads `stueckliste.csv`; rerun after `gen_netlist.py`)
- Full CAD model (enclosure, board, modules, all cables): `python hardware/gehaeuse/gen_modell3d.py out.step --check` (needs `pip install build123d`; loads KiCad
  STEP models from GitLab into `~/.cache/einot-kicad-3d`; cable routes and wire colours live only in that script)
- Simulation: `cmake -S sim -B build-sim && cmake --build build-sim -j && ./build-sim/musikbox_sim`
  (env `MB_SIM_HTTP_PORT=8180` because 8080 is taken on the user's machine)

## Hardware (current focus)

Design: finished modules on a hand-solderable 2-layer THT carrier board v1.3, 139.5 x 99.5 mm (x from X0 = -40 to
99.5 in `build_pcb.py`: the left 40 mm hold charger, protection board and DAC).
Review fixes 2026-12-02 (external review + own checks): U1 row pitch 22.86 mm (verified from Espressif's
DXF_ESP32-S3-DevKitC-1_V1.1: board 25.40 wide, pins 1.27 from each edge; 25.4 was wrong), so column-B parts under
U1 are vertical resistors (FP_RV); board narrowed 5 mm and moved in the enclosure (PX -32, PY 60, battery holder
4 mm forward) so U6's antenna and the rear corner posts clear; JLC CPL uses pad-bbox centre, not pin 1;
R13/R14 = 0 ohm (GY-PCM5102 already has 470 ohm); series R: 33 ohm I2S (R15-17), 2k2 SD_MODE (R18), 1k HP_DET
(R19), 1k BT_EN/TX/RX (R20-22); JP3 isolates U6 5V (BT_5V) for USB flashing; extra decoupling C16-C18.
Debug: J10/J11 2x3 ESP-Prog pinout (EN 3V3 TXD0 GND RXD0 IO0) for S3 (GPIO43/44/0, EN) and U6; J12 1x8 logic
analyser header. Firmware: SD 20 MHz (10 MHz fallback), I2S pins GPIO_DRIVE_CAP_1.
Uncommitted v1.3 edits from another tool (teardrops, JLC serial placeholder, real module outlines for U2-U4,
1.0 mm text) were kept; its reversed S7V8F3 pin order was rejected (Matteo: SHDN VIN GND VOUT, check on module).
- U1 ESP32-S3-DevKitC-1 compatible with WROOM-1-**N16R8** (e.g. Waveshare ESP32-S3-DEV-KIT-N16R8),
  on 2 x 1x22 sockets, rows 22.86 mm apart; fed at the 3V3 pin, its 5V pin stays open
- U2 Pololu S7V8F3 -> +3V3 (always on); U3 Pololu U1V11F5 -> +5V_SW, SHDN on GPIO42, off in deep sleep
- U4 Adafruit MAX98357A on VSYS (battery); SD pin driven by GPIO7 -> left channel only, firmware mixes mono
- U5 74AHCT125 level shifter for the WS2812 ring data (GPIO21)
- U6 ESP32-DevKitC V4 (WROOM-32E) = Bluetooth co-processor, because the S3 has only BLE and headphones need
  classic BT (A2DP). Listens on the same I2S bus as the amp (IO26 BCLK, IO25 WS, IO33 DIN), UART to the S3
  (S3 GPIO47 -> IO18, IO19 -> S3 GPIO2), EN on GPIO48. Fed from +5V_SW at its 5V pin (off in deep sleep),
  its 3V3 pin stays open. Placed bottom right, rotated 270, antenna over the right edge (keepout "Antenne 2").
- Pad modules U7 TP5000 charger, U8 1S LiFePO4 protection board, U9 GY-PCM5102 DAC: footprints
  `Musikbox:Modul_*` generated from `PAD_MODULES` in `gen_netlist.py` = silk outline (assumed body size) + labelled
  THT pads left/right; the module is stuck on with foam tape and wired to the pads (variants differ in size).
  Not in the JLC BOM/CPL (`HAND_MODULES`). Power path: cell at J1 -> U8 B+/B- (nets BAT_P/BAT_N) -> P+ = VBAT_IN
  -> switch J2 -> VSYS; **P- is board GND**. U7 charger B+/B- on VBAT_IN/GND (charges with the switch off),
  IN+ from J9 (USB_5V, from the USB-C breakout on the back wall).
- 3.5 mm headphone jack (redesign 2026-12-01, both BT and wired): U9 on the same I2S bus (SCK pad to GND), its
  L/R out through R13/R14 (0 ohm bridges) to J8 (L R GND DET) -> panel-mount jack in the front wall (left, above the
  battery holder, enclosure `JACK`).
  Jack switch between GND and GPIO3 (HP_DET), internal pull-up only (disabled before deep sleep):
  closed = no plug (LOW), open = plugged (HIGH). Module solder jumper XSMT must be H.
  Firmware: `EvType::JackChanged` from `controls.cpp`, `audio_out::set_headphones(bt, jack)`; any headphone ->
  amp off, stereo, headphone volume cap; losing the last headphone pauses. Sim: panel checkbox / console `j`.
- Off-board on connectors: LiFePO4 26650 cell (J1), USB-C breakout (J9), PN5180 (2x5 IDC), microSD breakout
  (SDIO 1-bit), LED ring, buttons, EC11, headphone jack (J8). TP5000 must be set to 3.6 V.

Single source of truth: `hardware/tools/gen_netlist.py` (PARTS, NETS). Everything else is generated:
- `gen_netlist.py` -> `kicad/musikbox-traeger.net`, DevKit footprint `kicad/Musikbox.pretty/`, CSVs
- `gen_kicad.py` -> schematic `.kicad_sch` (one wire stub + label per pin), `Musikbox.kicad_sym`, `.kicad_pro`
  (net classes Power 0.8 mm / Default 0.3 mm, JLCPCB-friendly rules)
- `build_pcb.py` (run with KiCad's python, needs `pcbnew`) -> `.kicad_pcb`: placement table `PLACE`,
  outline, M3 holes, GND zones both layers, antenna keepout. Steps: `place`, `dsn`, `ses`
- `build_all.ps1` (Windows) runs all of the above, optional `-Route` with Freerouting, then
  `kicad-cli` ERC/DRC (`hardware/kicad/reports/`) and Gerber + drill zip (`hardware/kicad/fertigung/`)

Status (2026-11-29): tested with KiCad 10.0.8. `build_all.ps1 -Route` runs end to end: ERC 0,
DRC 0 violations / 0 unconnected / 0 schematic-parity issues, Gerbers + drill in `fertigung/`.
GND zones use min width 0.3 mm: with 0.25 the fill left necks < 0.2 mm near R8/C8 (connection_width).
- JLCDFM (2026-11-30): silkscreen 0.2 mm everywhere; `build_pcb.py` `clip_silk` cuts silk lines within
  0.2 mm of pads / near vias (after place, ses, stitch); stitching avoids reference texts; mounting holes are
  plated `MountingHole_3.2mm_M3_Pad` on GND (no NPTH). `tools/check_silk.py` checks this (`reports/silk.rpt`,
  run by `build_all.ps1`). `lib_footprint_mismatch` is ignored on purpose (clipped footprint silk).
- JLC assembly files: `tools/gen_jlc_assembly.py` -> `fertigung/*-bom-jlc.csv` + `*-cpl-jlc.csv` (from the board,
  Gerber coordinates, H* omitted, LCSC numbers in its `LCSC` dict, checked on LCSC/JLCPCB pages 2026-11-30; U1/U6 left
  empty because each footprint holds two header strips). All parts are THT.
- Freerouting 2.6 needs **Java 25**; the build uses a portable JRE in `hardware/tools/jre/`
  (git-ignored) if present, else `java` from PATH. `freerouting.jar` also lives in `hardware/tools/`.
- Schematic uses global labels so net names match the board (no `/` prefix); unused pins get
  `unconnected-(Ref-Pin-PadN)` nets on the board; footprints carry the `Description`/`Bezug` fields.
- Python zone fill ignores project rules, so DRC runs with `--refill-zones --save-board`.
- `place` adds 0.5 mm rule areas "Rand 1-4" (no tracks/vias) along the outline: Freerouting otherwise ends up
  0.002 mm under the 0.3 mm edge clearance. `nudge_texts` (after ses/stitch, or `build_pcb.py silk`) moves
  footprint and board texts off router vias (via hole taken from position + drill: fresh vias have no hole shape).
- JLCPCB tuning: all vias 0.4/0.8 mm, net class `PowerTrunk` 1.2 mm for
  VBAT_IN/VSYS/+5V_SW/BAT_P/BAT_N/USB_5V (Power 0.8 mm for +3V3/GND), silk >= 0.15 mm. GND is exported to the DSN without
  pours, so Freerouting gives it real tracks (as a "plane" net it left boxed-in GND pads unconnected).
  `ses` adds GND stitching vias (perimeter + around U1-U5, J3, J4); `build_pcb.py stitch` redoes only them.
  Drill files: PTH and NPTH separate; drill maps go to `reports/`, not into the upload zip.
- DevKit courtyard covers only the two socket strips: the flat THT parts between the rows sit under the module.
- `build_pcb.py place` overwrites the board: after hand routing in KiCad, don't rerun `place` or `-Route`.
Before ordering: confirm module pin order against the real boards (assumed: Pololu SHDN VIN GND VOUT,
MAX98357A LRC BCLK DIN GAIN SD GND VIN). If different, change `NETS` and regenerate.

Pin map firmware <-> board (must stay in sync with `main/Kconfig.projbuild`):
I2S BCLK 4, LRCK 5, DOUT 6, AMP_EN 7; PN5180 RST 8, BUSY 9, NSS 10, MOSI 11, SCK 12, MISO 13;
PLAY 14 (wakes from deep sleep), ENC A/B 15/16, NEXT 17, PREV 18; BAT ADC 1 (divider 1:2);
BT UART TX 47 / RX 2, BT EN 48; SD CLK 39, CMD 41, D0 40; LED data 21; 5 V enable 42; headphone jack detect 3.
GPIO 35-37 are taken by octal PSRAM; 0, 3, 45, 46 are strapping pins; 38 is free (onboard RGB LED on some boards).

Bluetooth protocol S3 <-> co-processor: text lines over UART, documented in `main/bt_link.h`; parser
`util::parse_bt_line` is host-tested. In the sim, `sim/src/bt_module.cpp` models the co-processor.

Hardware concept doc (Claude Docs): "Musikbox: Elektronik mit Trägerplatine".

# Einot – Musikbox (open-source Toniebox alternative)

Owner: Matteo. Kids' audio box for his son: put an RFID figure on the box and it plays an
audiobook, music from SD, an internet stream or Spotify. Docs, comments and UI texts are in
German (Swiss spelling: "ss", never "ß"); the user writes German or English.

## Repository layout

| Path | What |
|---|---|
| `main/` | ESP32-S3 firmware (ESP-IDF >= 5.3, C++20). Pin defaults in `main/Kconfig.projbuild` |
| `components/spotify_receiver/` | Spotify Connect behind an interface; cspot adapter + stub |
| `sim/` | PC simulation of the unmodified firmware (shims for ESP-IDF, browser panel on :8081) |
| `test/host/test_util.cpp` | host tests for `main/util.cpp` (61 tests) |
| `hardware/` | carrier PCB for modules: KiCad project, generators, BOM, wiring |
| `docs/` | tag file example |

Build/test commands:
- Firmware: `idf.py set-target esp32s3 && idf.py build` (cspot as submodule, see `third_party/README.md`)
- Host tests: `g++ -std=c++20 -Imain test/host/test_util.cpp main/util.cpp -o /tmp/tu && /tmp/tu`
- Simulation: `cmake -S sim -B build-sim && cmake --build build-sim -j && ./build-sim/musikbox_sim`
  (env `MB_SIM_HTTP_PORT=8180` because 8080 is taken on the user's machine)

## Hardware (current focus)

Design: finished modules on a hand-solderable 2-layer THT carrier board, 100 x 80 mm.
- U1 ESP32-S3-DevKitC-1 compatible with WROOM-1-**N16R8** (e.g. Waveshare ESP32-S3-DEV-KIT-N16R8),
  on 2 x 1x22 sockets, rows 25.4 mm apart; fed at the 3V3 pin, its 5V pin stays open
- U2 Pololu S7V8F3 -> +3V3 (always on); U3 Pololu U1V11F5 -> +5V_SW, SHDN on GPIO42, off in deep sleep
- U4 Adafruit MAX98357A on VSYS (battery); SD pin driven by GPIO7 -> left channel only, firmware mixes mono
- U5 74AHCT125 level shifter for the WS2812 ring data (GPIO21)
- Battery pack off-board: LiFePO4 26650 + 1S protection board + TP5000 charger (must be set to 3.6 V) + USB-C
- Off-board on connectors: PN5180 (2x5 IDC), microSD breakout (SDIO 1-bit), LED ring, buttons, EC11, optional PCM5102A headphones

Single source of truth: `hardware/tools/gen_netlist.py` (PARTS, NETS). Everything else is generated:
- `gen_netlist.py` -> `kicad/musikbox-traeger.net`, DevKit footprint `kicad/Musikbox.pretty/`, CSVs
- `gen_kicad.py` -> schematic `.kicad_sch` (one wire stub + label per pin), `Musikbox.kicad_sym`, `.kicad_pro`
  (net classes Power 0.8 mm / Default 0.3 mm, JLCPCB-friendly rules)
- `build_pcb.py` (run with KiCad's python, needs `pcbnew`) -> `.kicad_pcb`: placement table `PLACE`,
  outline, M3 holes, GND zones both layers, antenna keepout. Steps: `place`, `dsn`, `ses`
- `build_all.ps1` (Windows) runs all of the above, optional `-Route` with Freerouting, then
  `kicad-cli` ERC/DRC (`hardware/kicad/reports/`) and Gerber + drill zip (`hardware/kicad/fertigung/`)

Status: the KiCad generators were written without access to KiCad and are **untested**.
Next steps, in order:
1. Run `hardware\tools\build_all.ps1` with the installed KiCad; fix pcbnew/kicad-cli API errors.
2. Open the schematic/board in KiCad, check ERC, courtyard overlaps and placement; adjust `PLACE`.
3. Route (Freerouting via `-Route`, needs Java 21 + `freerouting.jar` in `hardware/tools/`, or by hand).
   `build_pcb.py place` overwrites the board, so don't rerun it after hand routing.
4. DRC must be clean (incl. `--schematic-parity`), then export Gerbers and drill files for JLCPCB.
5. Before ordering: confirm module pin order against the real boards (assumed: Pololu SHDN VIN GND VOUT,
   MAX98357A LRC BCLK DIN GAIN SD GND VIN). If different, change `NETS` and regenerate.

Pin map firmware <-> board (must stay in sync with `main/Kconfig.projbuild`):
I2S BCLK 4, LRCK 5, DOUT 6, AMP_EN 7; PN5180 RST 8, BUSY 9, NSS 10, MOSI 11, SCK 12, MISO 13;
PLAY 14 (wakes from deep sleep), ENC A/B 15/16, NEXT 17, PREV 18; BAT ADC 1 (divider 1:2);
headphone detect 2 (active high); SD CLK 39, CMD 41, D0 40; LED data 21; 5 V enable 42.
GPIO 35-37 are taken by octal PSRAM; 0, 3, 45, 46 are strapping pins; 47, 48 are free.

Hardware concept doc (Claude Docs): "Musikbox: Elektronik mit Trägerplatine".

# Musikbox – komplette Stückliste

Erzeugt von `hardware/tools/gen_bom.py` aus `stueckliste.csv` (Trägerplatine) und den Listen im Skript.
Nicht von Hand ändern. Preise sind grobe Schätzungen in CHF (Stand 2026) zur Budgetplanung.
Bestell-Links: konkrete AliExpress-Angebote sind Beispiele vom 1.12.2026 (Angebote verschwinden oft, Variante und Bewertungen vor dem Kauf prüfen); «Suche» öffnet eine AliExpress-Suche. Datenblätter liegen in [`datenblaetter/`](datenblaetter/).

| Gruppe | ca. CHF |
|---|---:|
| Module | 64 |
| Trägerplatine | 54 |
| Peripherie | 62 |
| Strom | 17 |
| Gehäuse | 55 |
| Figuren | 10 |
| **Total** | **261** |

## Module

| Pos | Menge | Bauteil | Spezifikation | Bezug (Beispiel) | ca. CHF | Hinweis / Ref | Links |
|---:|---:|---|---|---|---:|---|---|
| 1 | 1 | ESP32-S3-DevKitC-1 N16R8 (U1) | Mikrocontroller-Board, auf 2x Buchsenleiste 1x22 (Reihenabstand 22,86 mm laut Espressif-DXF v1.1) | Waveshare ESP32-S3-DEV-KIT-N16R8, Bastelgarage.ch, AliExpress | 18.00 |  | [AliExpress](https://www.aliexpress.com/item/1005004965720434.html) · [Datenblatt 1](datenblaetter/esp32-s3-wroom-1_datasheet.pdf) · [Datenblatt 2](datenblaetter/esp32-s3-devkitc-1_v1.1_schematic.pdf) |
| 2 | 1 | Pololu S7V8F3 (U2) | Abwaerts-/Aufwaertswandler 3,3 V, 1 A (Pinfolge SHDN VIN GND VOUT, vor dem Bestellen am Modul pruefen) | Pololu #2122 (S7V8F3), Pololu / Eckstein | 12.00 |  | [pololu.com](https://www.pololu.com/product/2122) · [Datenblatt](datenblaetter/tps63060_datasheet_s7v8f3.pdf) |
| 3 | 1 | Pololu U1V11F5 (U3) | Aufwaertswandler 5 V mit echter Abschaltung (Bauteile oben: SHDN VIN GND VOUT) | Pololu #2562 (U1V11F5), Pololu / Eckstein | 6.00 |  | [pololu.com](https://www.pololu.com/product/2562) · [Datenblatt](https://www.pololu.com/product/2562/specs) |
| 4 | 1 | MAX98357A Breakout (U4) | I2S-Verstaerker 3 W (Bauteile oben: LRC BCLK DIN GAIN SD GND VIN) | Adafruit #3006, Distrelec / Bastelgarage.ch | 7.00 |  | [AliExpress](https://www.aliexpress.com/item/1005006264217290.html) · [Datenblatt 1](datenblaetter/max98357a_datasheet.pdf) · [Datenblatt 2](datenblaetter/adafruit-max98357-guide.pdf) |
| 5 | 1 | 74AHCT125 (U5) | Pegelwandler 3,3 V -> 5 V fuer LED-Daten (DIP, gerne im Sockel) | SN74AHCT125N, Distrelec / Mouser | 1.00 |  | [AliExpress](https://www.aliexpress.com/item/1005005486069256.html) · [Datenblatt](datenblaetter/sn74ahct125_datasheet.pdf) |
| 6 | 1 | ESP32-DevKitC V4 (U6) | Bluetooth-Koprozessor fuer Kopfhoerer (A2DP), auf 2x Buchsenleiste 1x19 (Reihenabstand 25,4 mm pruefen) | Espressif ESP32-DevKitC-32E (WROOM-32E), Mouser / AliExpress | 12.00 |  | [Suche](https://www.aliexpress.com/w/wholesale-esp32-devkitc-v4-wroom-32e.html) · [Datenblatt 1](datenblaetter/esp32-wroom-32e_datasheet.pdf) · [Datenblatt 2](datenblaetter/esp32-devkitc-v4_schematic.pdf) · 38-Pin-DevKitC mit WROOM-32E nehmen, nicht das 30-Pin-DOIT-Board |
| 7 | 1 | TP5000 (U7) | Lademodul LiFePO4 (auf 3,6 V stellen), auf Modulplatz geklebt, 4 Draehte | TP5000-Modul 1 A, AliExpress (vor dem Einbau ohne Zelle auf 3,6 V pruefen) | 2.50 |  | [Suche](https://www.aliexpress.com/w/wholesale-tp5000-lifepo4-charger.html) · [Datenblatt](https://components101.com/sites/default/files/component_datasheet/TP5000-Datasheet.pdf) |
| 8 | 1 | Schutz 1S LiFePO4 (U8) | Schutzplatine 1S LiFePO4 (>= 3 A), auf Modulplatz geklebt, 4 Draehte | Schutzplatine 1S LiFePO4 >= 3 A, AliExpress | 1.50 |  | [Suche](https://www.aliexpress.com/w/wholesale-1s-bms-lifepo4.html) · Abschaltung ~3,65 V / ~2,5 V pruefen (Beschreibung oder Datenblatt des Verkaeufers) |
| 9 | 1 | PCM5102A (U9) | I2S-DAC fuer die Kopfhoererbuchse, auf Modulplatz geklebt, 9 Draehte | GY-PCM5102 (violett), AliExpress; Loetbruecken FLT L, DEMP L, XSMT H, FMT L | 4.00 |  | [AliExpress](https://www.aliexpress.com/item/4000049731410.html) · [Datenblatt](datenblaetter/pcm5102a_datasheet.pdf) |

## Trägerplatine

| Pos | Menge | Bauteil | Spezifikation | Bezug (Beispiel) | ca. CHF | Hinweis / Ref | Links |
|---:|---:|---|---|---|---:|---|---|
| 10 | 2 | JST-XH-Stiftleiste 2-pol. | stehend, B2B-XH-A | Distrelec / Reichelt / Sortiment | 0.30 | J1, J9 | [Suche](https://www.aliexpress.com/w/wholesale-jst-xh-connector.html) · [Datenblatt](datenblaetter/jst-xh_datasheet.pdf) |
| 11 | 1 | Wannenstecker 2x5 | 2,54 mm, stehend | Distrelec / Reichelt / Sortiment | 0.30 | J3 | [Suche](https://www.aliexpress.com/w/wholesale-idc-box-header-2x5.html) |
| 12 | 1 | JST-XH-Stiftleiste 5-pol. | stehend, B5B-XH-A | Distrelec / Reichelt / Sortiment | 0.15 | J4 | [Suche](https://www.aliexpress.com/w/wholesale-jst-xh-connector.html) · [Datenblatt](datenblaetter/jst-xh_datasheet.pdf) |
| 13 | 2 | JST-XH-Stiftleiste 3-pol. | stehend, B3B-XH-A | Distrelec / Reichelt / Sortiment | 0.30 | J5, J7 | [Suche](https://www.aliexpress.com/w/wholesale-jst-xh-connector.html) · [Datenblatt](datenblaetter/jst-xh_datasheet.pdf) |
| 14 | 2 | JST-XH-Stiftleiste 4-pol. | stehend, B4B-XH-A | Distrelec / Reichelt / Sortiment | 0.30 | J6, J8 | [Suche](https://www.aliexpress.com/w/wholesale-jst-xh-connector.html) · [Datenblatt](datenblaetter/jst-xh_datasheet.pdf) |
| 15 | 1 | PROG-S3 | Connector_PinHeader_2.54mm:PinHeader_2x03_P2.54mm_Vertical | Distrelec / Reichelt / Sortiment | 0.20 | J10 |  |
| 16 | 1 | PROG-BT | Connector_PinHeader_2.54mm:PinHeader_2x03_P2.54mm_Vertical | Distrelec / Reichelt / Sortiment | 0.20 | J11 |  |
| 17 | 1 | SIGNALE | Connector_PinHeader_2.54mm:PinHeader_1x08_P2.54mm_Vertical | Distrelec / Reichelt / Sortiment | 0.20 | J12 |  |
| 18 | 2 | Widerstand 470k | Metallschicht 0,25 W, 1 %, axial RM 7,62 | Distrelec / Reichelt / Sortiment | 0.20 | R1, R2 | [AliExpress](https://www.aliexpress.com/item/1005006706508149.html) · 30-Werte-Sortiment; 33 Ohm und 0 Ohm fehlen oft (0 Ohm: Drahtbruecke geht auch) |
| 19 | 1 | Widerstand 4k7 | Metallschicht 0,25 W, 1 %, axial RM 7,62 | Distrelec / Reichelt / Sortiment | 0.10 | R3 | [AliExpress](https://www.aliexpress.com/item/1005006706508149.html) · 30-Werte-Sortiment; 33 Ohm und 0 Ohm fehlen oft (0 Ohm: Drahtbruecke geht auch) |
| 20 | 1 | Widerstand 330 | Metallschicht 0,25 W, 1 %, axial RM 7,62 | Distrelec / Reichelt / Sortiment | 0.10 | R4 | [AliExpress](https://www.aliexpress.com/item/1005006706508149.html) · 30-Werte-Sortiment; 33 Ohm und 0 Ohm fehlen oft (0 Ohm: Drahtbruecke geht auch) |
| 21 | 4 | Widerstand 33 | Metallschicht 0,25 W, 1 %, axial RM 7,62 | Distrelec / Reichelt / Sortiment | 0.40 | R5, R15, R16, R17 | [AliExpress](https://www.aliexpress.com/item/1005006706508149.html) · 30-Werte-Sortiment; 33 Ohm und 0 Ohm fehlen oft (0 Ohm: Drahtbruecke geht auch) |
| 22 | 7 | Widerstand 10k | Metallschicht 0,25 W, 1 %, axial RM 7,62 | Distrelec / Reichelt / Sortiment | 0.70 | R6, R7, R8, R9, R10, R11, R12 | [AliExpress](https://www.aliexpress.com/item/1005006706508149.html) · 30-Werte-Sortiment; 33 Ohm und 0 Ohm fehlen oft (0 Ohm: Drahtbruecke geht auch) |
| 23 | 2 | Widerstand 0 | Metallschicht 0,25 W, 1 %, axial RM 7,62 | Distrelec / Reichelt / Sortiment | 0.20 | R13, R14 | [AliExpress](https://www.aliexpress.com/item/1005006706508149.html) · 30-Werte-Sortiment; 33 Ohm und 0 Ohm fehlen oft (0 Ohm: Drahtbruecke geht auch) |
| 24 | 1 | Widerstand 2k2 | Metallschicht 0,25 W, 1 %, axial RM 7,62 | Distrelec / Reichelt / Sortiment | 0.10 | R18 | [AliExpress](https://www.aliexpress.com/item/1005006706508149.html) · 30-Werte-Sortiment; 33 Ohm und 0 Ohm fehlen oft (0 Ohm: Drahtbruecke geht auch) |
| 25 | 4 | Widerstand 1k | Metallschicht 0,25 W, 1 %, axial RM 7,62 | Distrelec / Reichelt / Sortiment | 0.40 | R19, R20, R21, R22 | [AliExpress](https://www.aliexpress.com/item/1005006706508149.html) · 30-Werte-Sortiment; 33 Ohm und 0 Ohm fehlen oft (0 Ohm: Drahtbruecke geht auch) |
| 26 | 1 | Kondensator 470u 10V | Elko radial, Low-ESR | Distrelec / Reichelt / Sortiment | 0.40 | C1 | [Suche](https://www.aliexpress.com/w/wholesale-470uf-10v-low-esr.html) |
| 27 | 6 | Kondensator 10u | Keramik, RM 5 mm, X5R/X7R, 10 V | Distrelec / Reichelt / Sortiment | 0.90 | C2, C5, C13, C14, C17, C18 | [AliExpress](https://www.aliexpress.com/i/2251832188935068.html) |
| 28 | 1 | Kondensator 100u 10V | Elko radial, Low-ESR | Distrelec / Reichelt / Sortiment | 0.40 | C3 | [Suche](https://www.aliexpress.com/w/wholesale-100uf-10v-electrolytic-capacitor.html) |
| 29 | 5 | Kondensator 100n | Keramik, RM 5 mm | Distrelec / Reichelt / Sortiment | 0.75 | C4, C6, C7, C15, C16 | [AliExpress](https://www.aliexpress.com/i/2251832188935068.html) |
| 30 | 5 | Kondensator 10n | Keramik, RM 5 mm | Distrelec / Reichelt / Sortiment | 0.75 | C8, C9, C10, C11, C12 | [AliExpress](https://www.aliexpress.com/i/2251832188935068.html) |
| 31 | 1 | Leiterplatte | 2 Lagen, 139,5 x 99,5 mm, 1,6 mm, HASL | JLCPCB (5 Stk. Mindestmenge) | 35.00 | Gerber-ZIP: hardware/kicad/fertigung/; Preis fuer 5 Stk. inkl. Versand | [jlcpcb.com](https://jlcpcb.com) |
| 32 | 4 | Buchsenleiste 1x22 | 2,54 mm, gerade | AliExpress / Distrelec | 2.40 | U1 (2) + Reserve | [AliExpress](https://www.aliexpress.com/item/33036413973.html) · 1x40 abschneiden (beim Schneiden geht ein Pin verloren) |
| 33 | 2 | Buchsenleiste 1x19 | 2,54 mm, gerade | AliExpress / Distrelec | 1.20 | U6; oder 1x22 kuerzen | [AliExpress](https://www.aliexpress.com/item/33036413973.html) · 1x40 abschneiden (beim Schneiden geht ein Pin verloren) |
| 34 | 2 | Buchsenleiste 1x4 | 2,54 mm | AliExpress / Distrelec | 0.40 | U2, U3 | [AliExpress](https://www.aliexpress.com/item/33036413973.html) · 1x40 abschneiden (beim Schneiden geht ein Pin verloren) |
| 35 | 1 | Buchsenleiste 1x7 | 2,54 mm | AliExpress / Distrelec | 0.30 | U4 | [AliExpress](https://www.aliexpress.com/item/33036413973.html) · 1x40 abschneiden (beim Schneiden geht ein Pin verloren) |
| 36 | 1 | IC-Sockel DIP-14 | Praezision oder Federkontakt | Distrelec | 0.40 | U5 | [Suche](https://www.aliexpress.com/w/wholesale-dip-14-ic-socket.html) |
| 37 | 1 | Stiftleiste 1x40 | 2,54 mm, abbrechbar | AliExpress / Distrelec | 0.50 | J2, JP1-JP3, TP1-TP4, J12 (1x8) | [Suche](https://www.aliexpress.com/w/wholesale-2.54mm-male-pin-header-40.html) |
| 38 | 1 | Stiftleiste 2x40 | 2,54 mm, zweireihig, abbrechbar | AliExpress / Distrelec | 0.60 | J10, J11 (je 2x3, ESP-Prog-Belegung) | [Suche](https://www.aliexpress.com/w/wholesale-2.54mm-double-row-male-pin-header-2x40.html) |
| 39 | 3 | Jumper | 2,54 mm | AliExpress | 0.30 | JP1 und JP3 gesteckt, JP2 Reserve | [Suche](https://www.aliexpress.com/w/wholesale-2.54mm-jumper-cap.html) |
| 40 | 1 | Schaumklebeband doppelseitig | ca. 1 mm, 20 cm | Baumarkt | 2.00 | U8 und U9 aufkleben; U7 (Lader wird warm) auf Waermeleitpad oder Nylon-Abstandshalter | [Suche](https://www.aliexpress.com/w/wholesale-double-sided-foam-tape-1mm.html) |
| 41 | 1 | Waermeleitpad doppelseitig klebend | ca. 20 x 20 mm, 1 mm | AliExpress | 1.50 | Lader U7 auf die Platine (Schaumband isoliert die Waerme) | [Suche](https://www.aliexpress.com/w/wholesale-thermal-pad-double-sided-adhesive.html) |
| 42 | 1 | Schaltdraht 0,25 mm² | verzinnt, 1 m | Sortiment | 1.00 | Module an ihre Loetpads (17 kurze Draehte) | [Suche](https://www.aliexpress.com/w/wholesale-24awg-solid-tinned-wire.html) |
| 43 | 4 | Abstandsbolzen M3 x 10 | Messing, Innen/Innen | AliExpress-Sortiment | 0.80 |  | [AliExpress](https://www.aliexpress.com/i/4000033816348.html) |
| 44 | 4 | Schraube M3 x 6 | Zylinderkopf | Sortiment | 0.20 | Platine auf Bolzen | [Suche](https://www.aliexpress.com/w/wholesale-m3-screw-assortment.html) |
| 45 | 4 | Senkschraube M3 x 12 | Senkkopf | Sortiment | 0.20 | Bolzen von unten durch den Boden | [Suche](https://www.aliexpress.com/w/wholesale-m3-countersunk-screw.html) |

## Peripherie

| Pos | Menge | Bauteil | Spezifikation | Bezug (Beispiel) | ca. CHF | Hinweis / Ref | Links |
|---:|---:|---|---|---|---:|---|---|
| 46 | 1 | RFID-Leser PN5180 | NFC-Modul 13,56 MHz, ISO 15693, mit Antenne | AliExpress | 12.00 | Masse nachmessen (Modell: 85 x 60 mm) | [AliExpress](https://de.aliexpress.com/item/4000268803623.html) · [Datenblatt](https://www.nxp.com/docs/en/data-sheet/PN5180A0XX_C3_C4.pdf) |
| 47 | 1 | Flachbandkabel 10-pol. mit 2 IDC-Buchsen 2x5 | 2,54 mm, ca. 20 cm | AliExpress / Distrelec | 2.50 | J3 zum PN5180; Pinbelegung siehe verdrahtung.csv | [Suche](https://www.aliexpress.com/w/wholesale-idc-10-pin-ribbon-cable-2x5.html) |
| 48 | 1 | LED-Ring 24 x WS2812B | Aussen 65,6 mm, innen 52,3 mm | Adafruit #1586 oder Nachbau | 10.00 | Nachbau: Lochkreis Ø59 nachmessen | [AliExpress](https://nl.aliexpress.com/item/32808302785.html) · [Datenblatt](datenblaetter/ws2812b_datasheet.pdf) |
| 49 | 1 | Lautsprecher 50 mm | Breitband, 4 Ohm, 3 W, Korb Ø <= 51 mm, Tiefe <= 30 mm | AliExpress, Visaton | 6.00 | muss in den LED-Ring passen; 8 Ohm geht, ist leiser | [AliExpress](https://nl.aliexpress.com/item/1005005556642188.html) |
| 50 | 3 | Arcade-Taster 24 mm | Schraubmutter, Mikroschalter, verschiedene Farben | AliExpress | 4.50 | Gewinde muss fuer 9 mm Holz reichen | [AliExpress](https://www.aliexpress.com/item/32807932269.html) |
| 51 | 1 | Drehgeber EC11 | 20 Rastungen, 6-mm-Achse (D oder geriffelt) | AliExpress / Distrelec | 1.50 | Taster im Drehgeber bleibt unbenutzt | [Suche](https://www.aliexpress.com/w/wholesale-ec11-rotary-encoder.html) · [Datenblatt](https://tech.alpsalpine.com/e/products/detail/EC11E15244G1/) |
| 52 | 1 | Drehknopf Ø30 | fuer 6-mm-Achse, MIT Madenschraube | AliExpress / Etsy | 3.00 | nicht nur aufgesteckt: Kleinteil, darf sich nicht abziehen lassen (EN 71-1) | [Suche](https://www.aliexpress.com/w/wholesale-6mm-shaft-knob-30mm.html) |
| 53 | 1 | Klinkenbuchse 3,5 mm stereo | Einbau, Gewinde M6 (Loch Ø6,2), mit Schaltkontakt | Distrelec / AliExpress | 2.00 | J8, Vorderwand; Kontakt muss beim Einstecken oeffnen (siehe README) | [Suche](https://www.aliexpress.com/w/wholesale-3.5mm-panel-mount-jack-with-switch.html) · Schaltkontakt noetig (5 Loetfahnen); PJ-392 hat keinen |
| 54 | 1 | microSD-Breakout | 3,3 V, ohne Pegelwandler | Adafruit #4682 | 4.00 | J4 | [adafruit.com](https://www.adafruit.com/product/4682) · [Datenblatt](datenblaetter/adafruit-microsd-spi-sdio-guide.pdf) · AliExpress-Module haben meist Pegelwandler (nur SPI): Adafruit #4682 oder 3,3-V-Modul ohne Wandler |
| 55 | 1 | microSD-Karte | 16-32 GB, FAT32 | beliebig | 8.00 |  | [Suche](https://www.aliexpress.com/w/wholesale-micro-sd-card-32gb.html) |
| 56 | 1 | JST-XH-Kabelsatz | 2- bis 6-pol., vorgecrimpt, je 20 cm | AliExpress-Sortiment | 5.00 | J1, J4-J9 | [AliExpress](https://www.aliexpress.com/i/3256806828232544.html) · [Datenblatt](datenblaetter/jst-xh_datasheet.pdf) |
| 57 | 1 | Litze 0,25 mm² | verschiedene Farben, je 1 m | Sortiment | 3.00 | Taster, Lautsprecher, Schalter | [Suche](https://www.aliexpress.com/w/wholesale-24awg-silicone-wire.html) |

## Strom

| Pos | Menge | Bauteil | Spezifikation | Bezug (Beispiel) | ca. CHF | Hinweis / Ref | Links |
|---:|---:|---|---|---|---:|---|---|
| 58 | 1 | Akku LiFePO4 26650 | 3,2 V, 3000-4000 mAh | Akkuteile.ch / Nkon | 10.00 | nur LiFePO4, kein Li-Ion | [Suche](https://www.aliexpress.com/w/wholesale-lifepo4-26650-battery.html) · Markenzelle bei Akkuteile.ch/Nkon ist verlaesslicher |
| 59 | 1 | Akkuhalter 1 x 26650 | mit Litzen | AliExpress | 2.00 | Litzen mit JST-XH-Stecker an J1 | [Suche](https://www.aliexpress.com/w/wholesale-26650-battery-holder.html) · vorgecrimpte JST-Kabel haben oft vertauschte Farben: Polaritaet vor dem Stecken messen |
| 60 | 1 | Sicherungshalter fliegend + Flachsicherung 3 A | Mini-Flachsicherung (ATM) oder 5x20-Halter | AliExpress / Distrelec | 1.50 | direkt am Plus des Akkuhalters: schuetzt Litzen und J1 (die Zelle liefert im Kurzschluss 30-50 A) | [Suche](https://www.aliexpress.com/w/wholesale-inline-mini-blade-fuse-holder.html) |
| 61 | 1 | USB-C-Buchse (Breakout) | nur Strom, MIT 5,1-kOhm-CC-Widerstaenden | AliExpress | 1.50 | ohne CC-Widerstaende liefern USB-C-Netzteile keinen Strom | [Suche](https://www.aliexpress.com/w/wholesale-usb-c-breakout-board.html) |
| 62 | 1 | Kippschalter Ein/Aus | 1-polig, >= 2 A, Gewinde M6 | Distrelec / AliExpress | 2.00 | an J2 | [AliExpress](https://www.aliexpress.com/i/4000484206722.html) |

## Gehäuse

| Pos | Menge | Bauteil | Spezifikation | Bezug (Beispiel) | ca. CHF | Hinweis / Ref | Links |
|---:|---:|---|---|---|---:|---|---|
| 63 | 1 | Birke-Multiplex 9 mm | Zuschnitt nach hardware/gehaeuse/zuschnitt.csv (ca. 660 x 310 mm) | Baumarkt (Jumbo, Hornbach) oder Schreinerei | 20.00 | 6 Platten |  |
| 64 | 1 | Vierkantleiste 12 x 12 mm | Buche (nicht Kiefer: Schrauben im Hirnholz), 0,5 m | Baumarkt | 3.00 | 4 Eckleisten zu 122 mm |  |
| 65 | 4 | Spanplattenschraube 3,5 x 25 | Senkkopf | Sortiment | 0.20 | Boden in die Eckleisten |  |
| 66 | 4 | Gummifuss Ø15 | selbstklebend | Baumarkt | 1.20 |  | [Suche](https://www.aliexpress.com/w/wholesale-self-adhesive-rubber-feet-15mm.html) |
| 67 | 4 | Abstandshalter 10 mm + Holzschraube 2,5 x 18 | fuer PN5180 | Sortiment | 0.80 | PN5180 unter die Figurenmulde | [Suche](https://www.aliexpress.com/w/wholesale-m3-nylon-standoff-10mm.html) |
| 68 | 1 | Holzleim | wasserfest (D3) | Baumarkt | 6.00 |  |  |
| 69 | 1 | Hartwachsoel | speichelfest nach EN 71-3 | Baumarkt (z. B. Osmo 3032) | 15.00 | Kleinmenge reicht |  |
| 70 | 1 | Schleifpapier | Koernung 120, 180, 240 | Baumarkt | 4.00 |  |  |
| 71 | 4 | Spanplattenschraube 3 x 16 | Senkkopf, Torx | Sortiment | 0.20 | Halteplatte Lautsprecher; hardware/gehaeuse Blatt 9-11 |  |
| 72 | 2 | Spanplattenschraube 2,5 x 8 | Senkkopf | Sortiment | 0.10 | Akkuhalter auf den Boden |  |
| 73 | 4 | Holzschraube 2,5 x 10 | Linsenkopf | Sortiment | 0.20 | USB-C- und microSD-Breakout auf die Konsolen |  |
| 74 | 1 | Moosgummi 2 mm, selbstklebend | EPDM oder Zellkautschuk, ca. 100 x 100 mm | Baumarkt / Bastelbedarf | 3.00 | Ring Ø67/Ø46: dichtet den Lautsprecher, drückt LED-Ring an |  |
| 75 | 3 | Kabelbinder 2,5 x 100 + Klebesockel |  | Sortiment | 0.90 | Akkuzelle im Halter sichern, Kabel bündeln |  |

## Figuren

| Pos | Menge | Bauteil | Spezifikation | Bezug (Beispiel) | ca. CHF | Hinweis / Ref | Links |
|---:|---:|---|---|---|---:|---|---|
| 76 | 10 | NFC-Tag ICODE SLIX/SLIX2 | ISO 15693, Sticker oder Scheibe Ø25 mm | AliExpress / Zipnfc | 10.00 | kein NTAG/MIFARE: der PN5180 liest hier ISO 15693 | [Suche](https://www.aliexpress.com/w/wholesale-icode-slix2-nfc-tag.html) |
| 77 | 10 | Spielfigur | Holz oder Kunststoff, Standfuss <= Ø65 mm | nach Wahl | 0.00 | Tag unter den Fuss kleben; vorhandene Tonies funktionieren auch |  |

## Werkzeug (nicht in der Summe)

Lötkolben, Seitenschneider, Abisolierzange, Multimeter, Akkuschrauber oder Ständerbohrmaschine, Holzbohrer 4/5/6,5/7 mm, Forstnerbohrer 15/16/24/70 mm, Stechbeitel, Zwingen, Feile.

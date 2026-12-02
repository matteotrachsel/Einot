# Musikbox – Open-Source-Firmware für eine Kinder-Hörbox

Figur auflegen → es spielt. Figur wegnehmen → Pause, die Stelle wird gemerkt.
Inhalte kommen von der SD-Karte, aus dem Internetradio oder von Spotify.

> **Stand:** Der Code ist vollständig geschrieben, aber **noch nie auf echter Hardware gelaufen**.
> Geprüft wurden bisher nur: Host-Tests der Hilfsfunktionen (61 Tests) und eine
> Syntaxprüfung aller Dateien gegen nachgebildete ESP-IDF-Schnittstellen.
> Zusätzlich läuft die komplette Firmware in einer PC-Simulation (siehe unten), in der Hörbuch,
> Fortsetzen, Internetradio, Tasten, Tiefschlaf und die Spotify-Steuerung durchgespielt wurden.
> Rechne beim ersten Build und auf der ersten Platine mit Korrekturen. Die Stellen mit dem
> höchsten Risiko sind unten unter [Bekannte Grenzen](#bekannte-grenzen-und-offene-punkte) aufgeführt.

## Funktionen

| Bereich | Umfang |
|---|---|
| RFID | PN5180, ISO-15693-Tags (ICODE SLIX/SLIX2, wie in Tonies). Auflegen = Start, Wegnehmen = Pause |
| SD-Karte | MP3-Ordner, natürlich sortiert („Folge 2“ vor „Folge 10“). Modi: Hörbuch (Position merken), immer von vorne, Zufall |
| Internetradio | MP3-Streams, auch `.m3u`/`.pls`, automatische Neuverbindung |
| Spotify | Box erscheint als Spotify-Connect-Lautsprecher; ein Tag startet Album, Playlist, Titel, Podcast oder Hörbuch über die offizielle Web-API. Position wird beim Wegnehmen gemerkt |
| Steuerkarten | Schlaf-Timer 15/30/60 min, Stopp, Akkustand |
| Bedienung | Drehknopf (Lautstärke), Play/Pause (lang: Stopp), Vor, Zurück |
| Kopfhörer | Bluetooth-Kopfhörer (A2DP) über einen ESP32-Koprozessor ([`bt_bridge/`](bt_bridge/README.md)): in der Weboberfläche suchen und koppeln, danach verbindet die Box sie selbst. Eigene Maximallautstärke, Tasten am Kopfhörer bedienen die Box, beim Trennen pausiert sie. Dazu eine 3,5-mm-Buchse in der Front (PCM5102A-DAC): Einstecken schaltet den Lautsprecher ab, Ausstecken pausiert. Kabel und Bluetooth spielen auch gleichzeitig |
| LED-Ring | Zustand, Lautstärke, Akku, Fehler |
| Energie | Tiefschlaf ohne Wiedergabe; im Schlaf alle 1,5 s kurz nach einer Figur schauen; nach 12 h nur noch per Taste |
| Weboberfläche | `http://musikbox.local`: Figuren zuordnen, Spotify verbinden, WLAN, Lautstärkegrenzen |

## Ohne Hardware testen: PC-Simulation

Im Ordner [`sim/`](sim/README.md) liegt eine Simulation, in der die unveränderte Firmware auf dem
Laptop läuft. Die Box wird im Browser bedient (Figuren auflegen, Tasten, LED-Ring), der Ton kommt aus
den Lautsprechern, Spotify wird über die echte Web-API gesteuert.

```bash
cmake -S sim -B build-sim && cmake --build build-sim -j
cd build-sim && ./musikbox_sim      # Panel: http://localhost:8081, Box: http://localhost:8080
```

## Hardware

Zielplattform ist ein **ESP32-S3 mit 16 MB Flash und 8 MB PSRAM** (z. B. ESP32-S3-DevKitC-1 N16R8).
Der ESP32-WROVER der ESPuino-Complete-Platine hat für Spotify zu wenig Speicher.

| Teil | Empfehlung |
|---|---|
| Mikrocontroller | ESP32-S3-DevKitC-1 N16R8 |
| RFID | PN5180-Modul |
| Verstärker | MAX98357A (I2S), 3 W an 4 Ω |
| SD-Karte | microSD-Modul ohne Pegelwandler (3,3 V), FAT32 |
| Bedienung | Drehgeber mit Taster, 2–3 Taster |
| LEDs | WS2812-Ring, 24 LEDs |
| Akku | LiFePO4 mit Schutzschaltung, Spannungsteiler 1:2 an GPIO 1 |
| Bluetooth | ESP32-DevKitC V4 (WROOM-32E) als Koprozessor, eigene Firmware in `bt_bridge/`. Der S3 kann nur Bluetooth LE, Kopfhörer brauchen klassisches Bluetooth |
| Kopfhörerbuchse | PCM5102A-Modul (GY-PCM5102) am selben I2S-Bus, 220 Ω in Serie, 3,5-mm-Einbaubuchse mit Schaltkontakt an GPIO 3 |

### Standard-Pins (änderbar in `idf.py menuconfig` → *Musikbox Hardware*)

| Funktion | GPIO | | Funktion | GPIO |
|---|---|---|---|---|
| PN5180 SCK | 12 | | I2S BCLK | 4 |
| PN5180 MOSI | 11 | | I2S LRCK | 5 |
| PN5180 MISO | 13 | | I2S DOUT | 6 |
| PN5180 NSS | 10 | | Verstärker SD (Enable) | 7 |
| PN5180 BUSY | 9 | | Bluetooth-Modul UART TX / RX | 47 / 2 |
| PN5180 RST | 8 | | SD CLK / CMD / D0 | 39 / 41 / 40 |
| Taste Play (weckt) | 14 | | Drehgeber A / B | 15 / 16 |
| Taste Vor / Zurück | 17 / 18 | | LED-Daten | 21 |
| Akku-Messung (ADC1) | 1 | | 5-V-Schiene ein | 42 |
| Bluetooth-Modul EN | 48 | | Kopfhörerbuchse erkannt | 3 |

Die Play-Taste muss an einem RTC-GPIO (0–21) hängen, sonst weckt sie die Box nicht.
GPIO 26–37 sind beim N16R8 von Flash und PSRAM belegt. Schaltplan, Stückliste und KiCad-Netzliste der Trägerplatine liegen in `hardware/`.

## Bauen und flashen

Voraussetzung: [ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/get-started/) ab Version 5.3, gebaut mit 6.1.1
(ohne cspot, 2. Dezember 2026).

```bash
git clone <dein-repo> musikbox && cd musikbox
idf.py set-target esp32s3
idf.py menuconfig          # Pins pruefen, ggf. Spotify-Empfaenger ausschalten
idf.py build flash monitor
```

Die Bibliotheken MP3-Decoder, LED-Treiber und mDNS (ab ESP-IDF 6 auch cJSON) lädt ESP-IDF beim
ersten Build automatisch aus der Component Registry.

Unter Windows mit dem ESP-IDF Installation Manager (oder der VS-Code-Erweiterung) in PowerShell bauen,
nicht in Git Bash (idf.py verweigert MSYS):

```powershell
. C:\Espressif\tools\Microsoft.v6.1.1.PowerShell_profile.ps1
idf.py set-target esp32s3
idf.py build
```

### cspot einbinden (Spotify-Empfänger)

Der Spotify-Connect-Empfänger ist nicht Teil dieses Codes, sondern wird als Bibliothek eingebunden
(Begründung unten). Ohne ihn baut die Firmware trotzdem, Spotify-Tags funktionieren dann aber nicht.

```bash
git submodule add https://github.com/feelfreelinux/cspot third_party/cspot
git submodule update --init --recursive
# cspot erzeugt Protobuf-Code mit nanopb; im ESP-IDF-Python-Umfeld:
pip install protobuf grpcio-tools
```

Zum ersten Testen ohne Spotify: `menuconfig` → *Musikbox Spotify* → Empfänger ausschalten.

Wenn eine cspot-Version nicht mehr mit Spotify verbindet, lohnt der Blick auf den cspot-Stand in
[squeezelite-esp32](https://github.com/sle118/squeezelite-esp32), der dort laufend nachgezogen wird.
Angepasst werden muss dann nur `components/spotify_receiver/src/receiver_cspot.cpp`.

## Erste Inbetriebnahme

1. **SD-Karte vorbereiten** (FAT32): pro Figur ein Ordner unter `/audio`, darin MP3-Dateien.
   ```
   /audio/Globi am Zoo/01 Teil 1.mp3
   /audio/Globi am Zoo/02 Teil 2.mp3
   /audio/Schlaflieder/...
   ```
   Die Zuordnungen legt die Box selbst unter `/musikbox/tags.json` an.
2. **WLAN einrichten:** Beim ersten Start öffnet die Box das WLAN **Musikbox-Setup**
   (Passwort `musikbox`). Damit verbinden und `http://192.168.4.1` öffnen, unter
   *Einstellungen* das Heim-WLAN eintragen. Die Box startet neu.
3. **Figuren zuordnen:** `http://musikbox.local` öffnen, Figur auflegen. Die Tag-ID erscheint
   automatisch, Inhalt wählen, speichern.

## Spotify einrichten

Nötig: **Spotify Premium** und eine eigene App im Spotify-Developer-Dashboard. Seit Februar 2026
verlangt Spotify für solche Apps Premium und erlaubt höchstens fünf Nutzer, für die eigene Familie
reicht das.

1. Auf [developer.spotify.com/dashboard](https://developer.spotify.com/dashboard) eine App anlegen,
   „Web API“ ankreuzen und als Redirect URI genau `http://127.0.0.1:8888/callback` eintragen.
2. In der Weboberfläche unter *Spotify* die Client-ID speichern.
3. *Mit Spotify verbinden* → anmelden. Danach zeigt der Browser eine Fehlerseite auf 127.0.0.1.
   Das ist richtig: die **ganze Adresse** aus der Adresszeile kopieren und einfügen.
   (Spotify erlaubt `http`-Weiterleitungen nur an 127.0.0.1, daher der Umweg.)
4. **Einmal koppeln:** Spotify-App im gleichen WLAN öffnen und die Box als Lautsprecher wählen.
   Die Box speichert die Zugangsdaten und braucht das Handy danach nicht mehr.
5. Figur zuordnen: Typ *Spotify*, in der Spotify-App *Teilen → Link kopieren* und einfügen.

### Warum der Empfänger eine Bibliothek ist

Die Steuerung (Login, Tag → Inhalt, Pause, Position) läuft über Spotifys **offizielle** Web-API und
ist vollständig in dieser Firmware geschrieben. Den Audiostrom liefert Spotify dagegen nur über ein
nicht dokumentiertes, verschlüsseltes Protokoll. Dieses Protokoll und den Kopierschutz selbst
nachzubauen, ist bewusst nicht Teil dieses Projekts; dafür gibt es gepflegte Projekte wie cspot und
librespot. Auch deren Nutzung bewegt sich ausserhalb von Spotifys Nutzungsbedingungen; Spotify kann
den Zugang jederzeit ändern.

## Bedienung

| Aktion | Wirkung |
|---|---|
| Figur auflegen | Start, bei Hörbüchern an der gemerkten Stelle |
| Figur wegnehmen | Pause, Position wird gemerkt |
| Drehknopf | Lautstärke (begrenzt auf das eingestellte Maximum) |
| Play kurz | Pause / weiter; ohne Wiedergabe: Akkustand |
| Play lang (1,5 s) | Stopp |
| Vor / Zurück | nächster / vorheriger Titel (Zurück nach 5 s: Titelanfang) |

| LED-Ring | Bedeutung |
|---|---|
| blauer Lauf | startet |
| blaues Pulsieren | Einrichtungs-WLAN aktiv |
| ein weisser Punkt | bereit |
| grüner Lauf | spielt |
| orange | pausiert |
| weisser schneller Lauf | Spotify wird gestartet |
| lila Blinken | unbekannte Figur → in der Weboberfläche zuordnen |
| rotes Blinken | Fehler oder Akku leer |

## Aufbau des Codes

| Datei | Aufgabe |
|---|---|
| `main/main.cpp` | Start, Schnellprüfung nach dem Aufwachen |
| `main/app.cpp` | Steuerlogik: welches Tag spielt was, Pause, Schlaf |
| `main/pn5180.cpp`, `rfid.cpp` | RFID-Treiber und Abfrage-Task |
| `main/mp3_player.cpp` | MP3 von SD und Stream (libhelix) |
| `main/audio_output.cpp` | I2S-Ausgabe, Lautstärke, Quellenwahl |
| `main/tag_store.cpp` | Zuordnungen und Positionen auf der SD-Karte |
| `main/spotify_auth.cpp` | OAuth mit PKCE, Token-Erneuerung |
| `main/spotify_api.cpp` | Web-API: Gerät finden, Play, Pause, Position |
| `main/spotify_control.cpp` | Spotify-Befehle im Hintergrund-Task |
| `components/spotify_receiver/` | Schnittstelle zum Connect-Empfänger + cspot-Adapter |
| `main/web_ui.cpp`, `main/web/index.html` | Weboberfläche und REST-API |
| `main/controls.cpp`, `leds.cpp`, `power.cpp`, `wifi.cpp`, `sdcard.cpp` | Hardware und System |

## Tests

```bash
cd test/host
g++ -std=c++17 -Wall -Wextra -I../../main ../../main/util.cpp test_util.cpp -o test_util && ./test_util
```

## Bekannte Grenzen und offene Punkte

- **Nicht auf Hardware getestet.** Zuerst ohne Spotify flashen und Schritt für Schritt prüfen:
  PN5180 (Log zeigt die Firmware-Version), SD-Karte, Ton, dann WLAN und Spotify.
- **cspot-Adapter** (`receiver_cspot.cpp`, CMake-Einbindung): nach dem ESP32-Beispiel von cspot
  geschrieben, aber nicht gegen eine konkrete cspot-Version kompiliert. Besonders prüfen: Signatur
  des Daten-Callbacks, Ereignisnamen, ob `authenticate()` wiederverwendbare Zugangsdaten liefert.
- **Spotify-Web-API im Development Mode:** Spotify hat 2026 einzelne Endpunkte für neue Apps
  eingeschränkt. Die hier genutzten Player-Endpunkte (`/me/player/...`) sind Kernfunktionen; vor
  dem Bau mit der eigenen App kurz prüfen.
- **Hörbücher:** Spotifys eigene Hörbuch-Kategorie ist über Connect nicht in allen Ländern und
  Konten abspielbar. Hörspiele, die als Album erscheinen, laufen wie Musik.
- **Nur MP3.** AAC-Streams und M4A-Dateien werden nicht abgespielt.
- **Nur ISO-15693-Tags.** NTAG/MIFARE (ISO 14443) liest der Treiber nicht.
- **Aufwachen per Figur** über Timer-Abfrage statt der stromsparenderen LPCD-Funktion des PN5180;
  Standby-Verbrauch daher geschätzt einige mA (nicht gemessen).
- Die Box ist ein Eigenbau ohne CE-Prüfung: Laden nur unter Aufsicht.

## Lizenz

Der eigene Code dieses Projekts kann unter einer Lizenz deiner Wahl veröffentlicht werden (z. B. MIT).
Eingebundene Bibliotheken (cspot, libhelix-mp3, led_strip, mdns) haben eigene Lizenzen.

# Musikbox-Simulator (PC)

Die **unveränderte Firmware** aus `../main` läuft auf deinem Laptop. Nachgebildet wird nur die
Hardware des ESP32: RFID-Leser, Tasten, Drehknopf, LED-Ring, Akku, SD-Karte, WLAN und Ton.
Bedient wird die virtuelle Box im Browser oder in der Konsole.

| Was | Wie in der Simulation |
|---|---|
| RFID-Leser | Chipmodell des PN5180 an der SPI-Schnittstelle. Der echte Treiber `pn5180.cpp` spricht damit |
| Figuren | Buttons im Bedienpanel (6 virtuelle Tags) |
| Tasten, Drehknopf, Akku | Bedienpanel oder Konsole |
| Bluetooth-Kopfhörer | Modell des ESP32-Koprozessors am UART, zwei virtuelle Kopfhörer (ein/aus, Tasten) im Panel. Gekoppelt wird in der Weboberfläche |
| LED-Ring | Bedienpanel, live |
| SD-Karte | Ordner `sim_data/sd` |
| Ton | Lautsprecher des PCs, im Browser (Knopf „Ton im Browser“ im Panel) oder WAV-Datei |
| WLAN | verbindet sofort (abschaltbar) |
| Einstellungen (NVS) | Datei `sim_data/nvs.txt` |
| Tiefschlaf | Firmware schläft wirklich; die Simulation startet beim Aufwachen neu, der RTC-Speicher bleibt erhalten |
| Spotify | Echte Web-API; als Lautsprecher dient ein beliebiges Spotify-Gerät, z. B. die Spotify-App auf dem Laptop |

## Bauen

Voraussetzungen: CMake ab 3.18, ein C++20-Compiler, git und libcurl.

- **macOS:** Xcode Command Line Tools (`xcode-select --install`) und CMake (`brew install cmake`). libcurl ist dabei.
- **Linux (Debian/Ubuntu):** `sudo apt install build-essential cmake git libcurl4-openssl-dev`
- **Windows:** über WSL mit Ubuntu wie unter Linux.

Im Hauptordner des Projekts:

```bash
cmake -S sim -B build-sim
cmake --build build-sim -j
```

Beim ersten Mal lädt CMake cJSON, minimp3 (MP3-Decoder) und miniaudio (Tonausgabe) herunter.

## Starten

```bash
cd build-sim
./musikbox_sim
```

- **Bedienpanel:** http://localhost:8081, die virtuelle Box
- **Weboberfläche der Box:** http://localhost:8080, genau wie später auf dem ESP32

Alle Daten liegen in `build-sim/sim_data/`. Wer neu anfangen will, löscht diesen Ordner.

### Ton

Im Panel **„Ton im Browser einschalten“** klicken. Der Ton kommt dann aus dem Browser und
funktioniert immer, auch unter Windows/WSL ohne Audio-Unterstützung und auf dem Handy. Solange der
Browser zuhört, schweigt der PC-Lautsprecher, damit nichts doppelt spielt. Die Pegelanzeige daneben
zeigt, ob die Firmware gerade Ton erzeugt. Die Startlautstärke ist kindgerecht leise, mit „+“ im Panel
lauter drehen.

Lautsprecher-Ton direkt aus WSL braucht WSLg und `sudo apt install libpulse0`. Findet die Simulation
kein Audiogerät, meldet sie das im Log und im Panel.

**Kein Ton?** Zuerst im Panel **„Testton“** klicken (Konsole: `t`). Hörst du den Dreiklang, funktioniert
der Ton am PC. Dann fehlt nur etwas zum Abspielen: Ohne MP3s auf der virtuellen SD-Karte und ohne eine
zugeordnete Figur bleibt die Box still. Das Panel zeigt dann einen Hinweis. Siehe *Erste Schritte*.

### Erste Schritte

1. **MP3s ablegen:** `build-sim/sim_data/sd/audio/<Ordner>/*.mp3`, ein Ordner pro Figur
   (Ordner nach dem ersten Start, der ihn anlegt).
2. **WLAN einrichten:** Die Box startet wie neu im Einrichtungsmodus. In der Weboberfläche unter
   *Einstellungen* einen beliebigen WLAN-Namen eintragen und speichern. Die Box startet neu und ist „verbunden“.
3. **Figur zuordnen:** Im Panel *Figur 1* anklicken. Die Box blinkt lila (unbekannt), in der
   Weboberfläche erscheint die Tag-ID. Ordner wählen, speichern.
4. **Spielen:** Figur im Panel wegnehmen und wieder auflegen.

### Konsolenbefehle

| Befehl | Wirkung |
|---|---|
| `1` … `9` | Figur auflegen |
| `r` | Figur wegnehmen |
| `p` / `P` | Play kurz / lang (Stopp) |
| `n` / `b` | Vor / Zurück |
| `+` / `-` | Drehknopf |
| `h` | Kopfhörer 1 ein/aus |
| `k <taste>` | Taste am Kopfhörer: `playpause`, `next`, `prev`, `volup`, `voldown` |
| `t` | Testton |
| `bat 2950` | Akkuspannung in mV |
| `wait 2000` | warten (für Skripte) |
| `q` | beenden |

Befehle lassen sich auch als Skript einspeisen: `printf "1\nwait 5000\nr\nq\n" | ./musikbox_sim`

## Spotify testen

**Mit deinem Konto:**

1. Spotify-App auf dem Laptop öffnen und kurz etwas abspielen, damit sie als Gerät sichtbar ist.
2. In der Weboberfläche der Box unter *Einstellungen* den **Namen der Box** genau auf den
   Gerätenamen setzen, den Spotify für den Laptop anzeigt (z. B. „MacBook Pro von Matteo“).
3. Spotify einrichten wie im Haupt-README (Developer-App, Redirect-URI `http://127.0.0.1:8888/callback`,
   Client-ID, verbinden, Adresse einfügen).
4. Figur mit einem Spotify-Link zuordnen. Auflegen startet die Wiedergabe in der Spotify-App,
   Wegnehmen pausiert und merkt die Stelle.

**Ohne Konto und ohne Internet** mit dem mitgelieferten Testserver:

```bash
python3 sim/tools/mock_spotify.py --device "Musikbox" &
cd build-sim
MB_SIM_SPOTIFY_API=http://127.0.0.1:9200/v1 MB_SIM_SPOTIFY_ACCOUNTS=http://127.0.0.1:9200 ./musikbox_sim
```

Client-ID beliebig eintragen, *Mit Spotify verbinden*: Der Testserver leitet sofort weiter, die Adresse
aus der Adresszeile einfügen. Der Testserver prüft PKCE wie Spotify und protokolliert jede Anfrage in
`mock_spotify.log`.

## Optionen (Umgebungsvariablen)

| Variable | Wirkung |
|---|---|
| `MB_SIM_AUDIO=wav` | Ton zusätzlich in `sim_data/audio_out.wav` (`browser` = nur Browser, `null` = stumm) |
| `MB_SIM_HTTP_PORT`, `MB_SIM_PANEL_PORT` | andere Ports (Standard 8080 / 8081) |
| `MB_SIM_LISTEN_ALL=1` | auch vom Handy im Heimnetz erreichbar |
| `MB_SIM_WIFI=off` | WLAN verbindet nie (Einrichtungsmodus testen) |
| `MB_SIM_NO_SD=1` | keine SD-Karte |
| `MB_SIM_FAST_STANDBY=1` | im Schlaf seltener nach Figuren schauen (weniger Neustarts) |

## Was die Simulation nicht zeigt

- **Timing des echten PN5180** (SPI-Takt, Antennenreichweite, Tag-Erkennung durch Holz). Das Modell
  befolgt das Protokoll aus dem Datenblatt, antwortet aber ideal.
- **Startzeit und Stromverbrauch** des ESP32 im Schlaf.
- **Speicherknappheit:** Auf dem PC gibt es keine Grenze bei 8 MB PSRAM.
- **cspot:** Der echte Spotify-Empfänger läuft nur auf dem ESP32. Hier übernimmt ein anderes Spotify-Gerät
  den Ton; die Steuerung über die Web-API ist dieselbe.
- **Klang** des Lautsprechers und des Verstärkers.

## Aufbau

| Datei | Bildet nach |
|---|---|
| `include/` | ESP-IDF-Header (gleiche Namen, eigene Inhalte) |
| `src/rtos.cpp` | FreeRTOS, Timer, Zufall, Schlaf |
| `src/hardware.cpp` | GPIO, SPI + PN5180-Modell, Drehgeber, ADC, LED-Ring |
| `src/audio.cpp` | I2S → Lautsprecher/WAV |
| `src/net_storage.cpp` | WLAN, mDNS, SD-Karte |
| `src/http_client.cpp`, `http_server.cpp` | esp_http_client (libcurl), esp_http_server |
| `src/receiver_sim.cpp` | Spotify-Empfänger (steuert ein vorhandenes Spotify-Gerät) |
| `src/mp3_minimp3.cpp` | libhelix-MP3-Schnittstelle mit minimp3 |
| `src/bt_module.cpp` | UART und Bluetooth-Koprozessor (bt_bridge) mit virtuellen Kopfhörern |
| `src/panel_console.cpp`, `panel_html.h` | Bedienpanel und Konsole |
| `tools/mock_spotify.py` | Spotify-Testserver |

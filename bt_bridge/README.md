# bt_bridge – Bluetooth-Kopfhörer für die Musikbox

Der ESP32-S3 der Box kann WLAN und Bluetooth gleichzeitig, aber nur **Bluetooth LE**.
Bluetooth-Kopfhörer bekommen Musik über **A2DP**, und das ist klassisches Bluetooth. Deshalb sitzt
ein klassischer ESP32 (ESP32-DevKitC V4 mit WROOM-32E, Platz U6 auf der Trägerplatine) als
Koprozessor auf der Platine. Dieser Ordner enthält seine Firmware.

## Funktionsweise

- Der ESP32 hört als **I2S-Slave** am Audiobus der Box mit (IO26 BCLK, IO25 WS, IO33 DATA),
  parallel zum Verstärker. Sind Kopfhörer verbunden, schaltet der S3 den Verstärker aus und
  schickt Stereo.
- Der Ton wird bei Bedarf auf 44,1 kHz umgerechnet und per A2DP (SBC) gesendet.
- Tasten am Kopfhörer (AVRCP: Play, Pause, Vor, Zurück, Lautstärke) gehen an die Box zurück.
- Gesteuert wird alles vom S3 über **UART** (IO18 RX, IO19 TX, 115200 Baud). Das Zeilenprotokoll
  steht in [`main/bt_link.h`](../main/bt_link.h).
- Strom kommt aus der geschalteten 5-V-Schiene, also ist das Modul im Tiefschlaf aus. Solange keine
  Kopfhörer gekoppelt sind, hält der S3 das Modul über EN (GPIO48) im Reset.

## Bauen und flashen

ESP-IDF ab 5.3, Ziel **esp32** (nicht esp32s3). Das DevKitC über seinen eigenen USB-Anschluss flashen:

```bash
cd bt_bridge
idf.py set-target esp32
idf.py build flash monitor
```

Im Monitor (UART0) erscheint `bt_bridge 1.0 bereit`.

## Kopfhörer koppeln

In der Weboberfläche der Box unter *Bluetooth-Kopfhörer*:

1. Kopfhörer in den Kopplungsmodus bringen (meist die Einschalttaste lange drücken).
2. *Kopfhörer suchen*. Nach ca. 15 s erscheinen die gefundenen Audio-Geräte.
3. *Koppeln*. Die Box speichert die Kopfhörer und verbindet sie danach selbst, sobald sie
   eingeschaltet sind (neuer Versuch alle 15 s).

Werden die Kopfhörer während der Wiedergabe getrennt, pausiert die Box, statt plötzlich laut über
den Lautsprecher weiterzuspielen.

## Noch nicht geprüft

Diese Firmware ist noch nicht auf echter Hardware gebaut und getestet. Beim ersten Aufbau prüfen:

- Rechts und links vertauscht? Beim klassischen ESP32 kann der I2S-Empfang im 16-Bit-Stereomodus die
  Kanäle tauschen. Dann in `a2d_data_cb` die beiden Kanäle tauschen.
- Pinfolge und Reihenabstand des DevKitC (Footprint `ESP32-DevKitC-V4_Socket`: 2 x 19 Pins, 25,4 mm).
  Nachbauten gibt es auch mit 22,86 mm Abstand; die passen nicht.
- Ein DevKitC mit WROVER-Modul geht nicht ohne Änderungen (dort sind IO16/17 von PSRAM belegt, und das
  Modul braucht mehr Strom). Nur WROOM-32E verwenden.

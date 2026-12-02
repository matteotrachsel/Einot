#pragma once
// Bluetooth-Kopfhoerer ueber den ESP32-Koprozessor (Firmware in bt_bridge/).
//
// Der ESP32-S3 kann nur Bluetooth LE; Kopfhoerer brauchen klassisches Bluetooth (A2DP).
// Deshalb sitzt ein ESP32-DevKitC auf der Traegerplatine. Er hoert am selben I2S-Bus mit
// wie der Verstaerker und schickt den Ton an die Kopfhoerer. Gesteuert wird er ueber
// UART mit einem Zeilenprotokoll (115200 Baud, "\n" am Zeilenende):
//
//   S3 -> Modul:  HELLO | SCAN | CONNECT <mac> | DISCONNECT | FORGET <mac> | RATE <hz>
//   Modul -> S3:  READY <version> | STATE idle|connecting|connected|disconnected [<mac>]
//                 FOUND <mac> <rssi> <name> | SCAN_END | KEY <taste> | ERR <text> | LOG <text>
//
// Tasten am Kopfhoerer (KEY play/pause/playpause/stop/next/prev/volup/voldown) werden zu
// denselben Ereignissen wie die Tasten der Box. Verbunden/getrennt meldet HeadphoneChanged.
//
// Das Modul haengt an der 5-V-Schiene (im Tiefschlaf aus) und laeuft nur, wenn Kopfhoerer
// gekoppelt sind oder gerade gesucht wird; sonst haelt EN es im Reset.
#include <cstdint>
#include <string>
#include <vector>

#include "esp_err.h"

namespace bt_link {
enum class State { Off, Starting, Idle, Connecting, Connected, NoModule };

struct Device {
    std::string mac, name;
    int rssi = 0;
};

struct Status {
    State state = State::Off;
    bool scanning = false;
    std::string paired_mac, paired_name;  // gespeicherte Kopfhoerer (leer = keine)
    std::string version;                  // Firmware des Moduls
    std::string error;                    // letzte Fehlermeldung
    std::vector<Device> found;            // Ergebnis der letzten Suche
};

// Ganz am Anfang von app_main, vor dem Einschalten der 5-V-Schiene: Modul im Reset halten,
// damit es bei der Schnellpruefung im Schlaf nicht jedes Mal hochfaehrt.
void hold_in_reset();

// Startet den UART-Task. Sind Kopfhoerer gespeichert, wird das Modul eingeschaltet und verbindet.
esp_err_t init(const std::string& paired_mac, const std::string& paired_name);

void start_scan();                                            // schaltet das Modul bei Bedarf ein
esp_err_t pair(const std::string& mac, const std::string& name);  // speichert und verbindet
void forget();                                                // Kopplung loeschen, Modul aus
void set_sample_rate(uint32_t hz);                            // vom Audioausgang bei jedem Wechsel

bool connected();
Status status();
const char* state_name(State s);
}  // namespace bt_link

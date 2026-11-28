#pragma once
// RFID-Task: fragt den PN5180 regelmaessig ab und meldet TagPlaced / TagRemoved.
#include <string>

#include "esp_err.h"

namespace rfid {
esp_err_t init();               // Treiber starten (ohne Task)
esp_err_t start_task();         // Abfrage-Task starten
// Einmal kurz nach einem Tag schauen (fuer das Aufwachen aus dem Schlaf).
// true + uid_hex, wenn ein Tag aufliegt.
bool probe_once(std::string& uid_hex);
std::string current_uid();      // aufliegender Tag oder ""
void power_down();
}  // namespace rfid

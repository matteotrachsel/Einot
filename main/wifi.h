#pragma once
// WLAN: verbindet sich mit dem Heimnetz. Ohne gespeichertes Netz (oder wenn die
// Verbindung 30 s lang scheitert) oeffnet die Box zusaetzlich den Zugangspunkt
// "Musikbox-Setup" (Passwort: musikbox), Weboberflaeche unter http://192.168.4.1
#include <string>

#include "esp_err.h"

namespace wifi {
esp_err_t init(const std::string& ssid, const std::string& pass, const std::string& hostname);
bool connected();
bool wait_connected(uint32_t timeout_ms);
bool setup_ap_active();
std::string ip();
int rssi();
void stop();  // vor dem Tiefschlaf
}  // namespace wifi

#pragma once
// Einstellungen im NVS-Flash (ueberleben Neustarts und Firmware-Updates)
#include <cstdint>
#include <string>

#include "esp_err.h"

struct Settings {
    std::string wifi_ssid;
    std::string wifi_pass;
    std::string device_name = "Musikbox";   // Name in der Spotify-App und im Netz
    std::string spotify_client_id;           // eigene App im Spotify-Developer-Dashboard
    uint8_t volume_start = 6;                // Lautstaerke nach dem Einschalten (0..20)
    uint8_t volume_max_speaker = 14;         // Obergrenze Lautsprecher
    uint8_t volume_max_headphone = 8;        // Obergrenze Kopfhoerer (Bluetooth und Buchse)
    uint16_t idle_sleep_min = 30;            // ohne Wiedergabe nach X Minuten schlafen
    std::string bt_mac;                      // gekoppelte Bluetooth-Kopfhoerer, leer = keine
    std::string bt_name;
};

namespace settings {
esp_err_t init();
Settings get();                  // Kopie, thread-sicher
esp_err_t save(const Settings& s);

// Grosse oder geheime Werte separat (nie an die Weboberflaeche ausgeliefert)
std::string get_secret(const char* key);
esp_err_t set_secret(const char* key, const std::string& value);
esp_err_t erase_secret(const char* key);

constexpr const char* KEY_SPOTIFY_REFRESH = "sp_refresh";
constexpr const char* KEY_CSPOT_BLOB = "cspot_blob";
}  // namespace settings

#pragma once
// Spotify Web API (offiziell dokumentiert): Geraete finden, Wiedergabe starten,
// pausieren, Position abfragen. https://developer.spotify.com/documentation/web-api
#include <cstdint>
#include <string>

#include "esp_err.h"

namespace spotify_api {
// Eigene Ergebniscodes (ausserhalb der ESP-IDF-Bereiche, 0x7000 ist z. B. esp_http_client)
constexpr esp_err_t ERR_NOT_LINKED = 0x1F001;    // keine Anmeldung / Token ungueltig
constexpr esp_err_t ERR_NO_DEVICE = 0x1F002;     // Box nicht in Spotify registriert
constexpr esp_err_t ERR_FORBIDDEN = 0x1F003;     // z. B. kein Premium, Inhalt gesperrt
constexpr esp_err_t ERR_RATE_LIMIT = 0x1F004;

struct PlaybackState {
    bool active = false;        // gibt es ueberhaupt eine Wiedergabe?
    bool is_playing = false;
    std::string device_id;
    std::string device_name;
    std::string context_uri;
    std::string item_uri;       // Titel, Episode oder Kapitel
    uint32_t progress_ms = 0;
};

// seen (optional): Namen aller Geraete, die Spotify gerade sieht, mit ", " getrennt
esp_err_t find_device(const std::string& name, std::string& id_out, std::string* seen = nullptr);
// uri: spotify:album:..., spotify:track:... ; offset_item: Titel innerhalb von Album/Playlist
esp_err_t play(const std::string& device_id, const std::string& uri, const std::string& offset_item,
               uint32_t position_ms);
esp_err_t resume(const std::string& device_id);
esp_err_t pause(const std::string& device_id);
esp_err_t next(const std::string& device_id);
esp_err_t previous(const std::string& device_id);
esp_err_t set_shuffle(const std::string& device_id, bool on);
esp_err_t get_state(PlaybackState& out);

const char* error_text(esp_err_t err);
}  // namespace spotify_api

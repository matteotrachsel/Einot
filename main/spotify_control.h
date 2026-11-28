#pragma once
// Verbindet Tags mit Spotify: startet den Connect-Empfaenger und arbeitet
// Web-API-Befehle in einem eigenen Task ab (Netzwerkaufrufe dauern bis zu Sekunden,
// die Bedienung der Box soll dabei nicht haengen).
#include <string>

#include "esp_err.h"
#include "tag_store.h"

namespace spotify_ctl {
struct Status {
    bool receiver_compiled_in = false;
    std::string receiver_state;
    bool linked = false;
    bool playing = false;
    std::string current_uid;
    std::string last_error;
};

esp_err_t init(const std::string& device_name);
void play_tag(const std::string& uid, const std::string& uri, TagMode mode);
void pause_tag(const std::string& uid, TagMode mode);  // pausiert und merkt sich die Position
void resume();
void pause();
void next();
void prev();
bool playing();
std::string current_uid();
Status status();
}  // namespace spotify_ctl

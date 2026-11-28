#pragma once
// Lokale Wiedergabe: MP3-Ordner von der SD-Karte oder Internetradio (MP3-Streams,
// auch .m3u/.pls-Listen). Laeuft in einem eigenen Task, Steuerung ueber Befehle.
#include <cstdint>
#include <string>

#include "esp_err.h"

namespace player {
enum class State { Stopped, Playing, Paused };

struct Status {
    State state = State::Stopped;
    std::string uid;          // Tag, das die Wiedergabe gestartet hat
    bool is_stream = false;
    uint32_t track = 0;       // 0-basiert
    uint32_t track_count = 0;
    uint32_t offset = 0;      // Byte-Position im aktuellen Titel
    std::string title;
};

esp_err_t init();
void play_folder(const std::string& uid, const std::string& folder, bool shuffle, uint32_t track, uint32_t offset);
void play_stream(const std::string& uid, const std::string& url);
void pause();
void resume();
void stop();
void next();
void prev();
Status status();
}  // namespace player

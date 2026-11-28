#pragma once
// Zuordnung Tag-ID -> Inhalt, gespeichert als JSON auf der SD-Karte
// (/sdcard/musikbox/tags.json), plus Fortsetzungspunkte (resume.json).
#include <cstdint>
#include <string>
#include <vector>

#include "esp_err.h"

enum class TagType : uint8_t { Folder, Stream, Spotify, Command };
enum class TagMode : uint8_t { Audiobook, Playlist, Shuffle };

struct TagEntry {
    std::string uid;
    std::string name;
    TagType type = TagType::Folder;
    std::string target;   // Ordner relativ zu /sdcard/audio, Stream-URL, spotify:-URI, Befehl
    TagMode mode = TagMode::Audiobook;
};

struct ResumeInfo {
    uint32_t track = 0;          // lokal: Titelnummer in der sortierten Ordnerliste
    uint32_t offset = 0;         // lokal: Byte-Position im Titel
    std::string sp_item;         // Spotify: zuletzt gespielter Titel / Kapitel
    uint32_t sp_position_ms = 0; // Spotify: Position darin
};

namespace tags {
esp_err_t init();
bool find(const std::string& uid, TagEntry& out);
std::vector<TagEntry> all();
esp_err_t put(const TagEntry& entry);     // anlegen oder ersetzen, sofort gespeichert
esp_err_t remove(const std::string& uid);

bool get_resume(const std::string& uid, ResumeInfo& out);
void set_resume(const std::string& uid, const ResumeInfo& info);  // nur im RAM
void clear_resume(const std::string& uid);
esp_err_t flush_resume();                  // auf SD schreiben (bei Pause/Schlaf)

const char* type_name(TagType t);
bool parse_type(const std::string& s, TagType& t);
const char* mode_name(TagMode m);
bool parse_mode(const std::string& s, TagMode& m);

// Eingaben aus der Weboberflaeche pruefen und normalisieren (z. B. Spotify-Link -> URI)
bool validate(TagEntry& e, std::string& error);
}  // namespace tags

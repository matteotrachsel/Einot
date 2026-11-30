#pragma once
// Plattformunabhaengige Hilfsfunktionen (ohne ESP-IDF), auf dem PC testbar:
// siehe test/host/test_util.cpp
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>

namespace util {

std::string url_encode(const std::string& in);
std::string url_decode(const std::string& in);

// Base64 nach RFC 4648; "url" = URL-sicheres Alphabet ohne Padding (PKCE)
std::string base64_encode(const uint8_t* data, size_t len);
std::string base64url_encode(const uint8_t* data, size_t len);

// Wert eines Query-Parameters aus einer ganzen URL oder nur dem Query-Teil.
// Beispiel: query_param("http://127.0.0.1:8888/callback?code=abc&state=x", "code") == "abc"
std::string query_param(const std::string& url_or_query, const std::string& key);

// application/x-www-form-urlencoded in eine Map zerlegen
std::map<std::string, std::string> parse_form(const std::string& body);

// Spotify-Link oder -URI normalisieren.
// Akzeptiert "spotify:album:ID", "https://open.spotify.com/album/ID?si=...",
// "https://open.spotify.com/intl-de/album/ID". Liefert uri = "spotify:album:ID", kind = "album".
bool parse_spotify_uri(const std::string& in, std::string& uri, std::string& kind);

// true fuer Typen, die als context_uri gestartet werden (Album, Playlist, ...),
// false fuer Einzeltitel (track, episode, chapter), die als "uris" gestartet werden.
bool spotify_kind_is_context(const std::string& kind);

// Tag-ID als Hex-Text. ISO 15693 sendet die UID mit dem niederwertigsten Byte zuerst;
// reverse=true gibt sie in der ueblichen Schreibweise aus (beginnt mit "E0").
std::string uid_to_hex(const uint8_t* uid, size_t len, bool reverse);

// Natuerliche Sortierung ohne Gross-/Kleinschreibung: "Folge 2" < "Folge 10"
bool natural_less(const std::string& a, const std::string& b);

// Dateiendung pruefen (ohne Gross-/Kleinschreibung), ext inkl. Punkt, z. B. ".mp3"
bool has_extension(const std::string& name, const char* ext);

// Pfad-Bestandteil gegen ".." und absolute Pfade pruefen (Web-Eingaben)
bool is_safe_relative_path(const std::string& path);

// Bluetooth-Adresse "aa:bb:cc:dd:ee:ff" (Hex, Gross- oder Kleinschreibung)
bool is_bt_mac(const std::string& s);

// Eine Zeile vom Bluetooth-Modul (bt_bridge/, UART-Textprotokoll, siehe bt_link.h).
//   READY <version>                      -> kind "READY", text = Version
//   STATE <zustand> [<mac>]              -> kind "STATE", word = Zustand, mac
//   FOUND <mac> <rssi> <name ...>        -> kind "FOUND", mac, number = RSSI, text = Name (darf leer sein)
//   SCAN_END                             -> kind "SCAN_END"
//   KEY <taste>                          -> kind "KEY", word = Taste
//   ERR <text> / LOG <text>              -> kind "ERR"/"LOG", text
struct BtLine {
    std::string kind, word, mac, text;
    int number = 0;
};
bool parse_bt_line(const std::string& line, BtLine& out);

// Ganze Zahl begrenzen
inline int clamp_int(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

}  // namespace util

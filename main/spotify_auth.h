#pragma once
// Anmeldung bei Spotify (OAuth 2.0 Authorization Code mit PKCE, ohne Client-Secret).
//
// Ablauf fuer Eltern (Weboberflaeche):
//  1. Im Spotify-Developer-Dashboard eine App anlegen, Redirect-URI
//     http://127.0.0.1:8888/callback eintragen, Client-ID in der Box speichern.
//  2. "Mit Spotify verbinden" -> Spotify-Login im Browser.
//  3. Spotify leitet auf 127.0.0.1 weiter; die Seite laedt nicht (das ist richtig).
//     Die komplette Adresse aus der Adresszeile kopieren und in der Box einfuegen.
// Spotify erlaubt http-Weiterleitungen nur an Loopback-Adressen, daher dieser Umweg.
#include <string>

#include "esp_err.h"

namespace spotify_auth {
constexpr const char* REDIRECT_URI = "http://127.0.0.1:8888/callback";
constexpr const char* SCOPES = "user-read-playback-state user-modify-playback-state user-read-currently-playing";

// Liefert die Login-Adresse (leer, wenn keine Client-ID gespeichert ist)
std::string begin_login();
// Eingefuegte Weiterleitungsadresse (oder nur der Code) gegen Tokens tauschen
esp_err_t finish_login(const std::string& pasted, std::string& error);
bool linked();
// Gueltiges Access-Token liefern, bei Bedarf erneuern. force_refresh nach HTTP 401.
esp_err_t access_token(std::string& out, bool force_refresh = false);
void unlink();
}  // namespace spotify_auth

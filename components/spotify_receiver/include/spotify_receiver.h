#pragma once
// Schnittstelle zum Spotify-Connect-Empfaenger.
//
// Der Empfaenger meldet die Box bei Spotify als Lautsprecher an und liefert PCM-Audio.
// Diese Schicht kapselt die eingebundene Bibliothek (derzeit cspot, siehe
// src/receiver_cspot.cpp). Wenn eine neuere Bibliothek kommt, wird nur die
// Implementierung getauscht; die restliche Firmware bleibt unveraendert.
// Ohne Bibliothek (CONFIG_MB_SPOTIFY_RECEIVER=n) wird src/receiver_stub.cpp gebaut.
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>

#include "esp_err.h"

namespace spotify_rx {

enum class State : uint8_t {
    Disabled,          // nicht eingebaut
    WaitingForPairing, // einmal in der Spotify-App die Box auswaehlen
    Connecting,
    Ready,             // bei Spotify registriert, per Web-API steuerbar
    Error,
};

struct Callbacks {
    // PCM 16 Bit verschraenkt; Rueckgabe: verarbeitete Frames
    std::function<size_t(const int16_t* pcm, size_t frames, uint8_t channels, uint32_t rate)> on_pcm;
    // Spotify spielt (true) oder pausiert (false)
    std::function<void(bool playing)> on_playing;
    // Wiederverwendbare Zugangsdaten zum Speichern (JSON); leer = loeschen
    std::function<void(const std::string& json)> on_credentials;
};

bool compiled_in();
esp_err_t start(const std::string& device_name, const std::string& stored_credentials, const Callbacks& cb);
State state();
const char* state_name(State s);

// Spotify-Connect-Discovery (Zeroconf) ueber den Webserver der Box:
// GET  /spotify_info?action=getInfo  -> zeroconf_info()
// POST /spotify_info (action=addUser) -> zeroconf_add_user(form)
std::string zeroconf_info();
bool zeroconf_add_user(const std::map<std::string, std::string>& form);

}  // namespace spotify_rx

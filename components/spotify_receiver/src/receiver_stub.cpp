// Platzhalter, wenn kein Spotify-Connect-Empfaenger eingebaut ist.
#include "spotify_receiver.h"

namespace spotify_rx {
bool compiled_in() { return false; }
esp_err_t start(const std::string&, const std::string&, const Callbacks&) { return ESP_ERR_NOT_SUPPORTED; }
State state() { return State::Disabled; }

const char* state_name(State s) {
    switch (s) {
        case State::Disabled: return "nicht eingebaut";
        case State::WaitingForPairing: return "wartet auf Kopplung";
        case State::Connecting: return "verbindet";
        case State::Ready: return "bereit";
        case State::Error: return "Fehler";
    }
    return "?";
}

std::string zeroconf_info() { return "{}"; }
bool zeroconf_add_user(const std::map<std::string, std::string>&) { return false; }
}  // namespace spotify_rx

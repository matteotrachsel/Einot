// Spotify-Empfaenger der Simulation.
//
// Statt cspot spielt ein beliebiges echtes Spotify-Connect-Geraet den Ton, z. B. die
// Spotify-App auf diesem Laptop. In der Weboberflaeche den "Namen der Box" genau auf
// den Geraetenamen setzen, den Spotify anzeigt. Die Firmware steuert dieses Geraet dann
// ueber die Web-API wie ihren eigenen Empfaenger. Dieser Ersatz fragt alle 2 s den
// Wiedergabestatus ab und meldet "spielt/pausiert" wie der echte Empfaenger.
#include <atomic>
#include <cctype>
#include <chrono>
#include <string>
#include <thread>

#include "esp_log.h"
#include "spotify_api.h"
#include "spotify_auth.h"
#include "spotify_receiver.h"

namespace spotify_rx {
namespace {
const char* TAG = "sim_rx";
std::atomic<State> s_state{State::Disabled};
Callbacks s_cb;
std::string s_name;

bool iequals(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (tolower(static_cast<unsigned char>(a[i])) != tolower(static_cast<unsigned char>(b[i]))) return false;
    }
    return true;
}

void poll_loop() {
    bool playing = false;
    int tick = 0;
    while (true) {
        if (!spotify_auth::linked()) {
            s_state = State::WaitingForPairing;
        } else {
            if (s_state != State::Ready || tick % 5 == 0) {
                std::string id;
                std::string seen;
                esp_err_t err = spotify_api::find_device(s_name, id, &seen);
                State next = err == ESP_OK ? State::Ready : State::WaitingForPairing;
                if (next != s_state.load()) {
                    if (next == State::Ready) sim_log('I', TAG, "Spotify-Geraet '%s' gefunden", s_name.c_str());
                    else sim_log('W', TAG, "Spotify-Geraet '%s' nicht gefunden. Spotify sieht: %s. Spotify-App oeffnen, etwas abspielen und in der Weboberflaeche den Namen der Box genau so setzen", s_name.c_str(), seen.empty() ? "kein Geraet" : seen.c_str());
                }
                s_state = next;
            }
            if (s_state == State::Ready) {
                spotify_api::PlaybackState st;
                if (spotify_api::get_state(st) == ESP_OK) {
                    bool now = st.active && st.is_playing && iequals(st.device_name, s_name);
                    if (now != playing) {
                        playing = now;
                        if (s_cb.on_playing) s_cb.on_playing(playing);
                    }
                }
            }
        }
        ++tick;
        std::this_thread::sleep_for(std::chrono::seconds(2));
    }
}
}  // namespace

bool compiled_in() { return true; }

esp_err_t start(const std::string& device_name, const std::string&, const Callbacks& cb) {
    s_cb = cb;
    s_name = device_name;
    s_state = State::Connecting;
    sim_log('I', TAG, "Simulierter Empfaenger: steuert das Spotify-Geraet '%s'", device_name.c_str());
    std::thread(poll_loop).detach();
    return ESP_OK;
}

State state() { return s_state.load(); }

const char* state_name(State s) {
    switch (s) {
        case State::Disabled: return "nicht eingebaut";
        case State::WaitingForPairing: return "Simulation: Spotify-Geraet nicht gefunden";
        case State::Connecting: return "verbindet";
        case State::Ready: return "Simulation: Spotify-Geraet bereit";
        case State::Error: return "Fehler";
    }
    return "?";
}

std::string zeroconf_info() { return "{}"; }
bool zeroconf_add_user(const std::map<std::string, std::string>&) { return false; }
}  // namespace spotify_rx

// Spotify-Connect-Empfaenger auf Basis von cspot (https://github.com/feelfreelinux/cspot).
//
// INTEGRATIONSSCHICHT: Diese Datei ist die einzige Stelle, die cspot direkt kennt.
// Aufrufe und Klassennamen folgen dem ESP32-Beispiel von cspot
// (targets/esp32/main/main.cpp) und cspot/include/LoginBlob.h, Stand Nov. 2026.
// Weicht die eingebundene cspot-Version davon ab, hier anpassen.
#include <atomic>
#include <cstring>
#include <memory>
#include <mutex>
#include <variant>
#include <vector>

#include "BellTask.h"
#include "BellUtils.h"
#include "CircularBuffer.h"
#include "Logger.h"
#include "esp_log.h"
#include "spotify_receiver.h"

#include <CSpotContext.h>
#include <LoginBlob.h>
#include <SpircHandler.h>

namespace spotify_rx {
namespace {
const char* TAG = "sp_rx";
constexpr uint32_t SAMPLE_RATE = 44100;   // cspot liefert 44,1 kHz, Stereo, 16 Bit
constexpr int AUTH_STORED_CREDENTIALS = 1; // Spotify AuthenticationType STORED_SPOTIFY_CREDENTIALS

std::atomic<State> s_state{State::Disabled};
Callbacks s_cb;
std::string s_name;

std::mutex s_blob_mutex;
std::shared_ptr<LoginBlob> s_blob;
std::atomic<bool> s_have_credentials{false};
std::atomic<bool> s_paused{true};
std::unique_ptr<bell::CircularBuffer> s_buffer;

void feed(uint8_t* data, size_t len) {
    size_t left = len;
    while (left > 0) {
        size_t w = s_buffer->write(data + (len - left), left);
        if (w == 0) BELL_SLEEP_MS(10);  // Puffer voll (z. B. pausiert): cspot ausbremsen
        left -= w;
    }
}

// Liest PCM aus dem Puffer und reicht es an die Audioausgabe weiter
class PcmPump : public bell::Task {
public:
    PcmPump() : bell::Task("sp_pcm", 6 * 1024, 9, 1) { startTask(); }

    void runTask() override {
        std::vector<uint8_t> buf(4096);
        size_t carry = 0;  // angefangener Frame (4 Bytes) aus dem letzten Lesevorgang
        while (true) {
            if (s_paused) {
                BELL_SLEEP_MS(20);
                continue;
            }
            size_t n = s_buffer->read(buf.data() + carry, buf.size() - carry);
            if (n == 0) {
                BELL_SLEEP_MS(10);
                continue;
            }
            size_t total = carry + n;
            size_t frames = total / 4;
            if (frames > 0 && s_cb.on_pcm) {
                s_cb.on_pcm(reinterpret_cast<const int16_t*>(buf.data()), frames, 2, SAMPLE_RATE);
            }
            carry = total - frames * 4;
            if (carry) memmove(buf.data(), buf.data() + frames * 4, carry);
        }
    }
};

class SessionTask : public bell::Task {
public:
    SessionTask() : bell::Task("cspot", 32 * 1024, 5, 1) { startTask(); }

    void runTask() override {
        while (true) {
            if (!s_have_credentials) {
                s_state = State::WaitingForPairing;
                ESP_LOGI(TAG, "Warte auf Kopplung: in der Spotify-App das Geraet '%s' waehlen", s_name.c_str());
                while (!s_have_credentials) BELL_SLEEP_MS(500);
            }
            s_state = State::Connecting;
            std::shared_ptr<LoginBlob> blob;
            {
                std::lock_guard<std::mutex> lock(s_blob_mutex);
                blob = s_blob;
            }
            try {
                auto ctx = cspot::Context::createFromBlob(blob);
                ctx->session->connectWithRandomAp();
                auto token = ctx->session->authenticate(blob);
                if (token.empty()) {
                    ESP_LOGW(TAG, "Anmeldung abgelehnt - gespeicherte Zugangsdaten verworfen");
                    forget();
                    continue;
                }
                // Wiederverwendbare Zugangsdaten sichern: naechster Start ohne Handy
                blob->authType = AUTH_STORED_CREDENTIALS;
                blob->authData = std::vector<uint8_t>(token.begin(), token.end());
                if (s_cb.on_credentials) s_cb.on_credentials(blob->toJson());

                ctx->session->startTask();
                auto handler = std::make_shared<cspot::SpircHandler>(ctx);
                handler->subscribeToMercury();
                handler->getTrackPlayer()->setDataCallback([](uint8_t* data, size_t bytes) { feed(data, bytes); });
                handler->setEventHandler([](std::unique_ptr<cspot::SpircHandler::Event> ev) { on_event(*ev); });

                s_state = State::Ready;
                ESP_LOGI(TAG, "Bei Spotify registriert als '%s'", s_name.c_str());
                while (true) ctx->session->handlePacket();
            } catch (const std::exception& e) {
                ESP_LOGE(TAG, "Verbindung verloren: %s", e.what());
            } catch (...) {
                ESP_LOGE(TAG, "Verbindung verloren");
            }
            s_state = State::Error;
            s_paused = true;
            if (s_cb.on_playing) s_cb.on_playing(false);
            BELL_SLEEP_MS(5000);
        }
    }

private:
    static void on_event(const cspot::SpircHandler::Event& ev) {
        switch (ev.eventType) {
            case cspot::SpircHandler::EventType::PLAY_PAUSE: {
                bool paused = std::get<bool>(ev.data);
                s_paused = paused;
                if (s_cb.on_playing) s_cb.on_playing(!paused);
                break;
            }
            case cspot::SpircHandler::EventType::PLAYBACK_START:
                s_buffer->emptyBuffer();
                s_paused = false;
                if (s_cb.on_playing) s_cb.on_playing(true);
                break;
            case cspot::SpircHandler::EventType::FLUSH:
            case cspot::SpircHandler::EventType::SEEK:
                s_buffer->emptyBuffer();
                break;
            default:
                break;
        }
    }

    static void forget() {
        std::lock_guard<std::mutex> lock(s_blob_mutex);
        s_blob = std::make_shared<LoginBlob>(s_name);
        s_have_credentials = false;
        if (s_cb.on_credentials) s_cb.on_credentials("");
    }
};

std::unique_ptr<PcmPump> s_pump;
std::unique_ptr<SessionTask> s_session;
}  // namespace

bool compiled_in() { return true; }

esp_err_t start(const std::string& device_name, const std::string& stored_credentials, const Callbacks& cb) {
    if (s_session) return ESP_ERR_INVALID_STATE;
    bell::setDefaultLogger();
    s_cb = cb;
    s_name = device_name;
    s_buffer = std::make_unique<bell::CircularBuffer>(128 * 1024);  // landet im PSRAM
    {
        std::lock_guard<std::mutex> lock(s_blob_mutex);
        s_blob = std::make_shared<LoginBlob>(device_name);
        if (!stored_credentials.empty()) {
            try {
                s_blob->loadJson(stored_credentials);
                s_have_credentials = true;
            } catch (...) {
                ESP_LOGW(TAG, "Gespeicherte Zugangsdaten unlesbar");
            }
        }
    }
    s_pump = std::make_unique<PcmPump>();
    s_session = std::make_unique<SessionTask>();
    return ESP_OK;
}

State state() { return s_state.load(); }

const char* state_name(State s) {
    switch (s) {
        case State::Disabled: return "nicht eingebaut";
        case State::WaitingForPairing: return "wartet auf Kopplung";
        case State::Connecting: return "verbindet";
        case State::Ready: return "bereit";
        case State::Error: return "Fehler, neuer Versuch";
    }
    return "?";
}

std::string zeroconf_info() {
    std::lock_guard<std::mutex> lock(s_blob_mutex);
    return s_blob ? s_blob->buildZeroconfInfo() : "{}";
}

bool zeroconf_add_user(const std::map<std::string, std::string>& form) {
    std::lock_guard<std::mutex> lock(s_blob_mutex);
    if (!s_blob) return false;
    if (s_state == State::Ready || s_state == State::Connecting) {
        ESP_LOGI(TAG, "Bereits verbunden, Kopplung ignoriert");
        return true;
    }
    std::map<std::string, std::string> query = form;  // loadZeroconfQuery erwartet nicht-const
    s_blob->loadZeroconfQuery(query);
    s_have_credentials = true;
    ESP_LOGI(TAG, "Kopplung von der Spotify-App erhalten");
    return true;
}
}  // namespace spotify_rx

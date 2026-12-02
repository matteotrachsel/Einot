#include "spotify_control.h"

#include <atomic>
#include <cstdint>
#include <mutex>
#include <utility>

#include "audio_output.h"
#include "esp_log.h"
#include "events.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "settings.h"
#include "spotify_api.h"
#include "spotify_auth.h"
#include "spotify_receiver.h"
#include "wifi.h"

namespace spotify_ctl {
namespace {
const char* TAG = "sp_ctl";

enum class CmdType { PlayTag, PauseTag, Resume, Pause, Next, Prev };
struct Cmd {
    // Konstruktor statt Aggregat: ESP-IDF 6 baut mit -Werror=missing-field-initializers
    explicit Cmd(CmdType t, std::string u = {}, std::string r = {})
        : type(t), uid(std::move(u)), uri(std::move(r)) {}
    CmdType type;
    std::string uid, uri;
    TagMode mode = TagMode::Audiobook;
};

QueueHandle_t s_queue = nullptr;
std::string s_device_name;
std::string s_device_id;          // nur im Worker-Task benutzt
std::atomic<bool> s_playing{false};
std::mutex s_mutex;               // schuetzt die Strings unten
std::string s_current_uid;
std::string s_last_error;
std::string s_no_device_hint;     // nur im Worker-Task geschrieben

void set_error(esp_err_t err) {
    std::lock_guard<std::mutex> lock(s_mutex);
    s_last_error = err == ESP_OK ? "" : spotify_api::error_text(err);
    if (err == spotify_api::ERR_NO_DEVICE && !s_no_device_hint.empty()) s_last_error += " (" + s_no_device_hint + ")";
}

// Geraete-ID der Box bei Spotify ermitteln. Nach dem Start braucht der Empfaenger
// einige Sekunden, bis er registriert ist; so lange wird gewartet.
esp_err_t ensure_device() {
    if (!s_device_id.empty()) return ESP_OK;
    if (!spotify_auth::linked()) return spotify_api::ERR_NOT_LINKED;
    if (!wifi::wait_connected(10000)) return ESP_ERR_TIMEOUT;
    for (int i = 0; i < 30 && spotify_rx::compiled_in() && spotify_rx::state() != spotify_rx::State::Ready; ++i) {
        vTaskDelay(pdMS_TO_TICKS(500));
    }
    esp_err_t err = spotify_api::ERR_NO_DEVICE;
    std::string seen;
    for (int i = 0; i < 6; ++i) {
        err = spotify_api::find_device(s_device_name, s_device_id, &seen);
        if (err != spotify_api::ERR_NO_DEVICE) break;
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
    if (err == ESP_OK) ESP_LOGI(TAG, "Geraete-ID: %s", s_device_id.c_str());
    if (err == spotify_api::ERR_NO_DEVICE) {
        // Hilft beim Einrichten: zeigt, wie die Geraete bei Spotify wirklich heissen
        s_no_device_hint = "Gesucht: '" + s_device_name + "', Spotify sieht: " +
                           (seen.empty() ? std::string("kein Geraet") : seen);
        ESP_LOGW(TAG, "%s", s_no_device_hint.c_str());
    }
    return err;
}

void do_play(const Cmd& c) {
    esp_err_t err = ensure_device();
    if (err == ESP_OK) {
        ResumeInfo r;
        bool resume = c.mode == TagMode::Audiobook && tags::get_resume(c.uid, r) && !r.sp_item.empty();
        err = spotify_api::play(s_device_id, c.uri, resume ? r.sp_item : "", resume ? r.sp_position_ms : 0);
        if (err == spotify_api::ERR_NO_DEVICE) {
            // Box hat sich neu registriert (neue ID): einmal neu suchen
            s_device_id.clear();
            err = ensure_device();
            if (err == ESP_OK) {
                err = spotify_api::play(s_device_id, c.uri, resume ? r.sp_item : "", resume ? r.sp_position_ms : 0);
            }
        }
        if (err == ESP_OK) spotify_api::set_shuffle(s_device_id, c.mode == TagMode::Shuffle);
    }
    set_error(err);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Start fehlgeschlagen: %s", spotify_api::error_text(err));
        events::post(EvType::SpotifyError, err, c.uid.c_str());
        return;
    }
    std::lock_guard<std::mutex> lock(s_mutex);
    s_current_uid = c.uid;
}

void do_pause_tag(const Cmd& c) {
    if (s_device_id.empty()) return;
    esp_err_t err = spotify_api::pause(s_device_id);
    if (err != ESP_OK) ESP_LOGW(TAG, "Pause: %s", spotify_api::error_text(err));
    if (c.mode != TagMode::Audiobook) return;
    // Position merken, um beim naechsten Auflegen genau dort weiterzumachen
    spotify_api::PlaybackState st;
    if (spotify_api::get_state(st) == ESP_OK && st.active && st.device_id == s_device_id && !st.item_uri.empty()) {
        ResumeInfo r;
        tags::get_resume(c.uid, r);
        r.sp_item = st.item_uri;
        r.sp_position_ms = st.progress_ms;
        tags::set_resume(c.uid, r);
        tags::flush_resume();
        ESP_LOGI(TAG, "Position gemerkt: %s @ %lu ms", r.sp_item.c_str(), static_cast<unsigned long>(r.sp_position_ms));
    }
}

void worker(void*) {
    while (true) {
        Cmd* c = nullptr;
        if (xQueueReceive(s_queue, &c, portMAX_DELAY) != pdTRUE) continue;
        switch (c->type) {
            case CmdType::PlayTag: do_play(*c); break;
            case CmdType::PauseTag: do_pause_tag(*c); break;
            case CmdType::Resume:
                if (ensure_device() == ESP_OK) set_error(spotify_api::resume(s_device_id));
                break;
            case CmdType::Pause:
                if (!s_device_id.empty()) spotify_api::pause(s_device_id);
                break;
            case CmdType::Next:
                if (!s_device_id.empty()) spotify_api::next(s_device_id);
                break;
            case CmdType::Prev:
                if (!s_device_id.empty()) spotify_api::previous(s_device_id);
                break;
        }
        delete c;
    }
}

void send(Cmd* c) {
    if (!s_queue || xQueueSend(s_queue, &c, pdMS_TO_TICKS(200)) != pdTRUE) delete c;
}
}  // namespace

esp_err_t init(const std::string& device_name) {
    s_device_name = device_name;
    s_queue = xQueueCreate(8, sizeof(Cmd*));
    if (!s_queue) return ESP_ERR_NO_MEM;
    // TLS-Handshakes brauchen viel Stack
    if (xTaskCreatePinnedToCore(worker, "sp_ctl", 8192, nullptr, 5, nullptr, 0) != pdPASS) return ESP_FAIL;

    if (!spotify_rx::compiled_in()) {
        ESP_LOGW(TAG, "Spotify-Empfaenger nicht eingebaut - Spotify-Tags spielen auf keinem Geraet");
        return ESP_OK;
    }
    static spotify_rx::Callbacks cb;
    cb.on_pcm = [](const int16_t* pcm, size_t frames, uint8_t ch, uint32_t rate) {
        return audio_out::write(AudioSource::Spotify, pcm, frames, ch, rate);
    };
    cb.on_playing = [](bool playing) {
        s_playing = playing;
        events::post(EvType::SpotifyPlaying, playing ? 1 : 0);
    };
    cb.on_credentials = [](const std::string& json) {
        if (json.empty()) {
            settings::erase_secret(settings::KEY_CSPOT_BLOB);
        } else {
            settings::set_secret(settings::KEY_CSPOT_BLOB, json);
        }
    };
    // Empfaenger erst starten, wenn das WLAN steht (blockiert den Start der Box nicht)
    auto starter = [](void*) {
        wifi::wait_connected(UINT32_MAX);
        spotify_rx::start(s_device_name, settings::get_secret(settings::KEY_CSPOT_BLOB), cb);
        vTaskDelete(nullptr);
    };
    return xTaskCreate(starter, "sp_rx_start", 4096, nullptr, 3, nullptr) == pdPASS ? ESP_OK : ESP_FAIL;
}

void play_tag(const std::string& uid, const std::string& uri, TagMode mode) {
    auto* c = new Cmd{CmdType::PlayTag, uid, uri};
    c->mode = mode;
    send(c);
}

void pause_tag(const std::string& uid, TagMode mode) {
    auto* c = new Cmd{CmdType::PauseTag, uid};
    c->mode = mode;
    send(c);
}

void resume() { send(new Cmd{CmdType::Resume}); }
void pause() { send(new Cmd{CmdType::Pause}); }
void next() { send(new Cmd{CmdType::Next}); }
void prev() { send(new Cmd{CmdType::Prev}); }

bool playing() { return s_playing.load(); }

std::string current_uid() {
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_current_uid;
}

Status status() {
    Status s;
    s.receiver_compiled_in = spotify_rx::compiled_in();
    s.receiver_state = spotify_rx::state_name(spotify_rx::state());
    s.linked = spotify_auth::linked();
    s.playing = s_playing.load();
    std::lock_guard<std::mutex> lock(s_mutex);
    s.current_uid = s_current_uid;
    s.last_error = s_last_error;
    return s;
}
}  // namespace spotify_ctl

#include "app.h"

#include <algorithm>
#include <cstdlib>
#include <mutex>

#include "audio_output.h"
#include "controls.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "events.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "leds.h"
#include "mp3_player.h"
#include "power.h"
#include "rfid.h"
#include "sdcard.h"
#include "settings.h"
#include "spotify_control.h"
#include "tag_store.h"
#include "wifi.h"

namespace app {
namespace {
const char* TAG = "app";

enum class Active { None, Local, Spotify };

// Zustand: wird nur im App-Task veraendert; s_mutex schuetzt das Lesen aus dem Webserver
std::mutex s_mutex;
Active s_active = Active::None;
bool s_paused = false;
TagEntry s_entry;              // Eintrag des aktiven Tags (uid leer = ohne Tag, z. B. aus der Spotify-App)
std::string s_last_uid;
int64_t s_last_activity_us = 0;
int64_t s_sleep_deadline_us = 0;
int64_t s_paused_at_us = 0;       // fuer verspaetete "spielt"-Meldungen von Spotify

int64_t now_us() { return esp_timer_get_time(); }

void touch_locked() { s_last_activity_us = now_us(); }

const char* active_name(Active a) {
    return a == Active::Local ? "local" : (a == Active::Spotify ? "spotify" : "none");
}

void update_leds() {
    if (s_active == Active::None) {
        leds::set_mode(wifi::setup_ap_active() && !wifi::connected() ? leds::Mode::Setup : leds::Mode::Idle);
    } else if (s_paused) {
        leds::set_mode(leds::Mode::Paused);
    } else {
        leds::set_mode(s_active == Active::Local ? leds::Mode::PlayingLocal : leds::Mode::PlayingSpotify);
    }
}

bool resumable_local() {
    return s_active == Active::Local && s_entry.type == TagType::Folder && s_entry.mode == TagMode::Audiobook &&
           !s_entry.uid.empty();
}

// Position des laufenden Hoerbuchs im RAM merken (auf SD erst bei Pause/Schlaf)
void remember_local_position() {
    if (!resumable_local()) return;
    player::Status st = player::status();
    if (st.state == player::State::Stopped || st.uid != s_entry.uid) return;
    ResumeInfo r;
    tags::get_resume(s_entry.uid, r);
    r.track = st.track;
    r.offset = st.offset;
    tags::set_resume(s_entry.uid, r);
}

void pause_current() {
    if (s_active == Active::None || s_paused) return;
    if (s_active == Active::Local) {
        remember_local_position();
        player::pause();
        tags::flush_resume();
    } else {
        if (!s_entry.uid.empty()) {
            spotify_ctl::pause_tag(s_entry.uid, s_entry.mode);
        } else {
            spotify_ctl::pause();
        }
    }
    audio_out::set_owner(AudioSource::None);  // sofort still, auch wenn Spotify noch antwortet
    s_paused = true;
    s_paused_at_us = now_us();
    update_leds();
}

void resume_current() {
    if (s_active == Active::None || !s_paused) return;
    if (s_active == Active::Local) {
        audio_out::set_owner(AudioSource::Local);
        player::resume();
    } else {
        audio_out::set_owner(AudioSource::Spotify);
        spotify_ctl::resume();
    }
    s_paused = false;
    update_leds();
}

void stop_current() {
    if (s_active == Active::Local) {
        remember_local_position();
        player::stop();
        tags::flush_resume();
    } else if (s_active == Active::Spotify && !s_paused) {
        if (!s_entry.uid.empty()) {
            spotify_ctl::pause_tag(s_entry.uid, s_entry.mode);
        } else {
            spotify_ctl::pause();
        }
    }
    audio_out::set_owner(AudioSource::None);
    s_active = Active::None;
    s_paused = false;
    s_entry = TagEntry{};
    update_leds();
}

void start_entry(const TagEntry& e) {
    s_entry = e;
    s_paused = false;
    switch (e.type) {
        case TagType::Folder: {
            if (!sdcard::mounted()) {
                leds::flash(leds::Flash::Error);
                s_entry = TagEntry{};
                return;
            }
            ResumeInfo r;
            bool resume = e.mode == TagMode::Audiobook && tags::get_resume(e.uid, r);
            audio_out::set_owner(AudioSource::Local);
            player::play_folder(e.uid, std::string(sdcard::AUDIO_DIR) + "/" + e.target, e.mode == TagMode::Shuffle,
                                resume ? r.track : 0, resume ? r.offset : 0);
            s_active = Active::Local;
            break;
        }
        case TagType::Stream:
            audio_out::set_owner(AudioSource::Local);
            player::play_stream(e.uid, e.target);
            s_active = Active::Local;
            break;
        case TagType::Spotify:
            audio_out::set_owner(AudioSource::Spotify);
            spotify_ctl::play_tag(e.uid, e.target, e.mode);
            s_active = Active::Spotify;
            leds::set_mode(leds::Mode::Busy);  // bis Spotify wirklich spielt
            return;
        case TagType::Command:
            break;
    }
    update_leds();
}

void run_command(const std::string& cmd) {
    if (cmd == "stop") {
        stop_current();
    } else if (cmd == "battery") {
        leds::show_battery(power::battery_percent());
    } else if (cmd.rfind("sleep:", 0) == 0) {
        int minutes = std::atoi(cmd.c_str() + 6);
        if (minutes > 0) {
            s_sleep_deadline_us = now_us() + int64_t(minutes) * 60 * 1000000;
            ESP_LOGI(TAG, "Schlaf-Timer: %d min", minutes);
            leds::flash(leds::Flash::Ok);
        } else {
            s_sleep_deadline_us = 0;
        }
    }
}

void on_tag_placed(const std::string& uid) {
    s_last_uid = uid;
    TagEntry e;
    if (!tags::find(uid, e)) {
        ESP_LOGI(TAG, "Unbekannter Tag %s - in der Weboberflaeche zuordnen", uid.c_str());
        leds::flash(leds::Flash::TagUnknown);
        return;
    }
    if (e.type == TagType::Command) {
        run_command(e.target);
        return;
    }
    if (s_active != Active::None && s_entry.uid == uid) {
        resume_current();  // dieselbe Figur wieder aufgelegt
        return;
    }
    stop_current();
    start_entry(e);
}

void on_tag_removed(const std::string& uid) {
    if (s_active != Active::None && s_entry.uid == uid) pause_current();
}

void on_play_pause() {
    if (s_active != Active::None) {
        if (s_paused) resume_current();
        else pause_current();
        return;
    }
    std::string uid = rfid::current_uid();
    if (!uid.empty()) {
        on_tag_placed(uid);  // Figur liegt noch auf: neu starten
    } else {
        leds::show_battery(power::battery_percent());
    }
}

void go_to_sleep(bool poll_tags) {
    ESP_LOGI(TAG, "Box geht schlafen");
    bool spotify_running = s_active == Active::Spotify && !s_paused;
    stop_current();
    // Spotify pausiert asynchron und speichert dabei die Hoerbuch-Position auf SD: abwarten
    if (spotify_running) vTaskDelay(pdMS_TO_TICKS(3000));
    tags::flush_resume();
    power::save_volume(audio_out::volume());
    std::string uid = rfid::current_uid();
    power::set_ignored_uid(uid.c_str());  // liegende Figur soll die Box nicht gleich wieder wecken
    leds::off();
    rfid::power_down();
    wifi::stop();
    sdcard::unmount();
    power::deep_sleep(poll_tags);
}

void handle(const Event& ev) {
    std::lock_guard<std::mutex> lock(s_mutex);
    switch (ev.type) {
        case EvType::TagPlaced:
            touch_locked();
            on_tag_placed(ev.uid);
            break;
        case EvType::TagRemoved:
            touch_locked();
            on_tag_removed(ev.uid);
            break;
        case EvType::BtnPlayPause:
            touch_locked();
            on_play_pause();
            break;
        case EvType::BtnPlayLong:
            touch_locked();
            stop_current();
            break;
        case EvType::BtnNext:
        case EvType::BtnPrev: {
            touch_locked();
            bool next = ev.type == EvType::BtnNext;
            if (s_active == Active::Local) {
                next ? player::next() : player::prev();
                if (s_paused) resume_current();
            } else if (s_active == Active::Spotify) {
                next ? spotify_ctl::next() : spotify_ctl::prev();
            }
            break;
        }
        case EvType::VolumeDelta:
            touch_locked();
            audio_out::set_volume(audio_out::volume() + ev.value);
            leds::show_level(audio_out::volume(), audio_out::VOLUME_STEPS);
            break;
        case EvType::HeadphoneChanged:
        case EvType::JackChanged: {
            const bool was = audio_out::headphone();
            bool bt = audio_out::headphone_bluetooth();
            bool jack = audio_out::headphone_jack();
            (ev.type == EvType::JackChanged ? jack : bt) = ev.value != 0;
            audio_out::set_headphones(bt, jack);
            if (ev.value) {
                leds::flash(leds::Flash::Ok);
            } else if (was && !audio_out::headphone() && s_active != Active::None && !s_paused) {
                // Letzter Kopfhoerer weg (ausgesteckt, Akku leer, ausser Reichweite):
                // nicht ploetzlich laut ueber den Lautsprecher
                ESP_LOGI(TAG, "Kopfhoerer getrennt: Pause");
                pause_current();
            }
            leds::show_level(audio_out::volume(), audio_out::VOLUME_STEPS);
            break;
        }
        case EvType::PlayerFinished:
            if (s_active == Active::Local && s_entry.uid == ev.uid) {
                tags::clear_resume(s_entry.uid);  // naechstes Mal von vorne
                tags::flush_resume();
                audio_out::set_owner(AudioSource::None);
                s_active = Active::None;
                s_entry = TagEntry{};
                update_leds();
            }
            break;
        case EvType::PlayerError:
            leds::flash(leds::Flash::Error);
            if (s_active == Active::Local) {
                audio_out::set_owner(AudioSource::None);
                s_active = Active::None;
                s_entry = TagEntry{};
                update_leds();
            }
            break;
        case EvType::SpotifyPlaying:
            if (ev.value) {
                if (s_active != Active::Spotify) {
                    // Wiedergabe kam von aussen (z. B. Handy) und uebernimmt die Box
                    stop_current();
                    s_active = Active::Spotify;
                }
                // Kurz nach einer Pause per Figur kann noch eine alte "spielt"-Meldung eintreffen
                bool stale = s_paused && now_us() - s_paused_at_us < 3LL * 1000000;
                if (!stale) {
                    s_paused = false;
                    audio_out::set_owner(AudioSource::Spotify);
                }
                touch_locked();
            } else if (s_active == Active::Spotify && !s_paused) {
                s_paused = true;
                audio_out::set_owner(AudioSource::None);
            }
            update_leds();
            break;
        case EvType::SpotifyError:
            leds::flash(leds::Flash::Error);
            if (s_active == Active::Spotify && s_entry.uid == ev.uid) {
                audio_out::set_owner(AudioSource::None);
                s_active = Active::None;
                s_entry = TagEntry{};
                update_leds();
            }
            break;
        case EvType::WebCommand:
            touch_locked();
            switch (static_cast<WebCmd>(ev.value & 0xFF)) {
                case WebCmd::PlayPause: on_play_pause(); break;
                case WebCmd::Stop: stop_current(); break;
                case WebCmd::Next: events::post(EvType::BtnNext); break;
                case WebCmd::Prev: events::post(EvType::BtnPrev); break;
                case WebCmd::PlayTag:
                    stop_current();
                    on_tag_placed(ev.uid);
                    break;
                case WebCmd::VolumeSet: audio_out::set_volume(ev.value >> 8); break;
            }
            break;
    }
}

void periodic(int64_t& last_save_us, int64_t& last_battery_us) {
    int64_t now = now_us();
    bool sleep_now = false;
    bool poll_tags = true;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        bool playing = s_active != Active::None && !s_paused;
        if (playing) touch_locked();

        if (resumable_local() && !s_paused && now - last_save_us > 30LL * 1000000) {
            remember_local_position();
            last_save_us = now;
        }

        if (s_sleep_deadline_us && now > s_sleep_deadline_us) {
            ESP_LOGI(TAG, "Schlaf-Timer abgelaufen");
            s_sleep_deadline_us = 0;
            sleep_now = true;
        }

        int idle_min = settings::get().idle_sleep_min;
        if (wifi::setup_ap_active() && !wifi::connected()) idle_min = std::max(idle_min, 60);
        if (!playing && idle_min > 0 && now - s_last_activity_us > int64_t(idle_min) * 60 * 1000000) {
            sleep_now = true;
        }

        if (now - last_battery_us > 60LL * 1000000) {
            last_battery_us = now;
            int pct = power::battery_percent();
            if (power::battery_critical()) {
                ESP_LOGW(TAG, "Akku leer");
                leds::flash(leds::Flash::BatteryLow);
                sleep_now = true;
                poll_tags = false;  // erst nach dem Laden wieder per Taste
            } else if (pct >= 0 && pct < 10) {
                leds::flash(leds::Flash::BatteryLow);
            }
        }
    }
    if (sleep_now) {
        std::lock_guard<std::mutex> lock(s_mutex);
        go_to_sleep(poll_tags);
    }
}
}  // namespace

void run() {
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        touch_locked();
        update_leds();
    }
    int64_t last_save = now_us(), last_battery = 0;
    while (true) {
        Event ev;
        if (events::receive(ev, 1000)) handle(ev);
        periodic(last_save, last_battery);
    }
}

Status status() {
    std::lock_guard<std::mutex> lock(s_mutex);
    Status s;
    s.active = active_name(s_active);
    s.paused = s_paused;
    s.active_uid = s_entry.uid;
    s.last_uid = s_last_uid;
    if (s_sleep_deadline_us) {
        int64_t left = s_sleep_deadline_us - now_us();
        s.sleep_timer_min = left > 0 ? static_cast<int>(left / 60000000) + 1 : 0;
    }
    return s;
}

void touch() {
    std::lock_guard<std::mutex> lock(s_mutex);
    touch_locked();
}
}  // namespace app

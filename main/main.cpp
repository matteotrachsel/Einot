// Musikbox – Open-Source-Firmware fuer eine Kinder-Hoerbox mit RFID-Figuren
//
// Startreihenfolge auf kurze Wartezeit optimiert: Figur erkennen und SD-Wiedergabe
// laufen, bevor das WLAN verbunden ist. Netzwerkdienste starten im Hintergrund.
#include <string>

#include "app.h"
#include "audio_output.h"
#include "bt_link.h"
#include "controls.h"
#include "esp_log.h"
#include "events.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "leds.h"
#include "mdns.h"
#include "mp3_player.h"
#include "power.h"
#include "rfid.h"
#include "sdcard.h"
#include "settings.h"
#include "spotify_control.h"
#include "spotify_receiver.h"
#include "tag_store.h"
#include "web_ui.h"
#include "wifi.h"

static const char* TAG = "main";

// Schnellpruefung nach dem Aufwachen per Timer: Liegt eine (neue) Figur auf?
// Nein -> sofort weiterschlafen. So kostet das Warten nur Millisekunden pro Intervall.
static bool quick_tag_check(bool& rfid_ready) {
    rfid_ready = rfid::init() == ESP_OK;
    if (!rfid_ready) power::deep_sleep(true);  // Leser stoert: nicht dauernd voll hochfahren
    std::string uid;
    if (!rfid::probe_once(uid)) {
        power::clear_ignored_uid();  // Figur wurde entfernt: beim naechsten Auflegen wecken
        rfid::power_down();
        power::deep_sleep(true);
    }
    if (uid == power::ignored_uid()) {
        rfid::power_down();
        power::deep_sleep(true);  // liegt noch vom Einschlafen dort
    }
    return true;
}

static void start_mdns(const std::string& name) {
    if (mdns_init() != ESP_OK) return;
    mdns_hostname_set("musikbox");
    mdns_instance_name_set(name.c_str());
    mdns_service_add(nullptr, "_http", "_tcp", 80, nullptr, 0);
    if (spotify_rx::compiled_in()) {
        // Spotify-Connect-Discovery: die App findet die Box im WLAN
        mdns_txt_item_t txt[] = {{"VERSION", "1.0"}, {"CPath", "/spotify_info"}, {"Stack", "SP"}};
        mdns_service_add(name.c_str(), "_spotify-connect", "_tcp", 80, txt, 3);
    }
}

extern "C" void app_main(void) {
    bool rfid_ready = false;
    power::WakeReason reason = power::wake_reason();
    bt_link::hold_in_reset();  // Modul haengt an der 5-V-Schiene: nicht bei jeder Schnellpruefung starten
    power::rail_5v(true);  // PN5180-Sender und LED-Ring brauchen die 5-V-Schiene
    if (reason == power::WakeReason::TagPoll) quick_tag_check(rfid_ready);
    power::reset_standby_counter();
    power::clear_ignored_uid();
    ESP_LOGI(TAG, "Musikbox startet (Grund: %d)", static_cast<int>(reason));

    events::init();
    ESP_ERROR_CHECK(settings::init());
    Settings cfg = settings::get();

    leds::init();
    leds::set_mode(leds::Mode::Boot);

    ESP_ERROR_CHECK(audio_out::init());
    audio_out::set_limits(cfg.volume_max_speaker, cfg.volume_max_headphone);
    controls::init();
    audio_out::set_rate_listener(bt_link::set_sample_rate);
    bt_link::init(cfg.bt_mac, cfg.bt_name);  // verbindet gespeicherte Kopfhoerer im Hintergrund
    int vol = power::saved_volume();
    audio_out::set_volume(reason != power::WakeReason::PowerOn && vol >= 0 ? vol : cfg.volume_start);

    power::init_battery();
    if (power::battery_critical()) {
        ESP_LOGW(TAG, "Akku zu leer zum Starten");
        leds::flash(leds::Flash::BatteryLow);
        vTaskDelay(pdMS_TO_TICKS(1000));
        power::deep_sleep(false);
    }

    if (sdcard::mount() == ESP_OK) {
        tags::init();
    } else {
        leds::flash(leds::Flash::Error);  // ohne SD laufen nur Streams und Spotify
    }
    ESP_ERROR_CHECK(player::init());

    if (!rfid_ready) rfid::init();
    rfid::start_task();

    // Netzwerk im Hintergrund
    wifi::init(cfg.wifi_ssid, cfg.wifi_pass, "musikbox");
    start_mdns(cfg.device_name);
    web_ui::start();
    spotify_ctl::init(cfg.device_name);

    app::run();
}

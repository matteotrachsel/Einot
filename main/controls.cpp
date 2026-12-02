#include "controls.h"

#include <cstdlib>

#include "driver/gpio.h"
#include "driver/pulse_cnt.h"
#include "esp_log.h"
#include "events.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

namespace controls {
namespace {
const char* TAG = "controls";
constexpr int POLL_MS = 10;
constexpr int DEBOUNCE_TICKS = 3;        // 30 ms
constexpr int LONG_PRESS_MS = 1500;

pcnt_unit_handle_t s_pcnt = nullptr;

struct Button {
    int gpio;
    EvType short_ev;
    bool has_long;
    bool stable = false;   // entprellter Zustand (true = gedrueckt)
    int counter = 0;
    int held_ms = 0;
    bool long_sent = false;
};

Button s_buttons[] = {
    {CONFIG_MB_BTN_PLAY, EvType::BtnPlayPause, true},
    {CONFIG_MB_BTN_NEXT, EvType::BtnNext, false},
    {CONFIG_MB_BTN_PREV, EvType::BtnPrev, false},
};

// Kopfhoererbuchse: Schaltkontakt gegen GND, mit Stecker offen (HIGH). Laenger entprellt als die Tasten.
constexpr int JACK_DEBOUNCE_TICKS = 10;  // 100 ms
bool s_jack = false;
int s_jack_counter = 0;

bool read_jack() { return CONFIG_MB_HP_DET >= 0 && gpio_get_level(static_cast<gpio_num_t>(CONFIG_MB_HP_DET)) == 1; }

void poll_jack() {
    if (CONFIG_MB_HP_DET < 0) return;
    bool raw = read_jack();
    if (raw == s_jack) {
        s_jack_counter = 0;
        return;
    }
    if (++s_jack_counter >= JACK_DEBOUNCE_TICKS) {
        s_jack = raw;
        s_jack_counter = 0;
        events::post(EvType::JackChanged, raw ? 1 : 0);
    }
}

bool read_pressed(int gpio) { return gpio >= 0 && gpio_get_level(static_cast<gpio_num_t>(gpio)) == 0; }

void poll_button(Button& b) {
    bool raw = read_pressed(b.gpio);
    if (raw != b.stable) {
        if (++b.counter >= DEBOUNCE_TICKS) {
            b.stable = raw;
            b.counter = 0;
            if (!raw) {  // losgelassen
                if (!b.long_sent) events::post(b.short_ev);
                b.held_ms = 0;
                b.long_sent = false;
            }
        }
    } else {
        b.counter = 0;
    }
    if (b.stable && b.has_long && !b.long_sent) {
        b.held_ms += POLL_MS;
        if (b.held_ms >= LONG_PRESS_MS) {
            b.long_sent = true;
            events::post(EvType::BtnPlayLong);
        }
    }
}

void task(void*) {
    int last_count = 0;
    int acc = 0;
    while (true) {
        for (auto& b : s_buttons) poll_button(b);
        poll_jack();

        if (s_pcnt) {
            int count = 0;
            pcnt_unit_get_count(s_pcnt, &count);
            acc += count - last_count;
            last_count = count;
            if (std::abs(count) > 5000) {  // weit vor dem Zaehlerlimit zuruecksetzen
                pcnt_unit_clear_count(s_pcnt);
                last_count = 0;
            }
            int detents = acc / CONFIG_MB_ENC_STEPS_PER_DETENT;
            if (detents != 0) {
                acc -= detents * CONFIG_MB_ENC_STEPS_PER_DETENT;
                events::post(EvType::VolumeDelta, detents);
            }
        }
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    }
}

esp_err_t init_encoder() {
    pcnt_unit_config_t ucfg = {};
    ucfg.low_limit = -10000;
    ucfg.high_limit = 10000;
    esp_err_t err = pcnt_new_unit(&ucfg, &s_pcnt);
    if (err != ESP_OK) return err;

    pcnt_glitch_filter_config_t filter = {};
    filter.max_glitch_ns = 1000;
    pcnt_unit_set_glitch_filter(s_pcnt, &filter);

    pcnt_chan_config_t a = {};
    a.edge_gpio_num = CONFIG_MB_ENC_A;
    a.level_gpio_num = CONFIG_MB_ENC_B;
    pcnt_channel_handle_t ch_a = nullptr;
    pcnt_new_channel(s_pcnt, &a, &ch_a);

    pcnt_chan_config_t b = {};
    b.edge_gpio_num = CONFIG_MB_ENC_B;
    b.level_gpio_num = CONFIG_MB_ENC_A;
    pcnt_channel_handle_t ch_b = nullptr;
    pcnt_new_channel(s_pcnt, &b, &ch_b);

    // Quadratur-Dekodierung (wie im ESP-IDF-Beispiel "rotary_encoder")
    pcnt_channel_set_edge_action(ch_a, PCNT_CHANNEL_EDGE_ACTION_DECREASE, PCNT_CHANNEL_EDGE_ACTION_INCREASE);
    pcnt_channel_set_level_action(ch_a, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE);
    pcnt_channel_set_edge_action(ch_b, PCNT_CHANNEL_EDGE_ACTION_INCREASE, PCNT_CHANNEL_EDGE_ACTION_DECREASE);
    pcnt_channel_set_level_action(ch_b, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE);

    gpio_pullup_en(static_cast<gpio_num_t>(CONFIG_MB_ENC_A));
    gpio_pullup_en(static_cast<gpio_num_t>(CONFIG_MB_ENC_B));

    pcnt_unit_enable(s_pcnt);
    pcnt_unit_clear_count(s_pcnt);
    return pcnt_unit_start(s_pcnt);
}
}  // namespace

esp_err_t init() {
    uint64_t mask = 0;
    for (auto& b : s_buttons) {
        if (b.gpio >= 0) mask |= 1ULL << b.gpio;
    }
    gpio_config_t io = {};
    io.pin_bit_mask = mask;
    io.mode = GPIO_MODE_INPUT;
    io.pull_up_en = GPIO_PULLUP_ENABLE;
    gpio_config(&io);
    if (CONFIG_MB_HP_DET >= 0) {
        // Nur interner Pull-up: im Tiefschlaf aus, also kein Ruhestrom ueber den geschlossenen Schaltkontakt
        io.pin_bit_mask = 1ULL << CONFIG_MB_HP_DET;
        gpio_config(&io);
        s_jack = read_jack();
        if (s_jack) events::post(EvType::JackChanged, 1);   // beim Start schon eingesteckt
    }

    // Wer die Box per Taste geweckt hat, haelt sie evtl. noch gedrueckt: nicht als Druck werten
    for (auto& b : s_buttons) {
        b.stable = read_pressed(b.gpio);
        b.long_sent = b.stable;
    }

    esp_err_t err = init_encoder();
    if (err != ESP_OK) ESP_LOGE(TAG, "Drehgeber: %s", esp_err_to_name(err));

    return xTaskCreatePinnedToCore(task, "controls", 3072, nullptr, 5, nullptr, 0) == pdPASS ? ESP_OK : ESP_FAIL;
}

bool play_button_pressed() { return read_pressed(CONFIG_MB_BTN_PLAY); }
}  // namespace controls

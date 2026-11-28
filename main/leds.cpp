#include "leds.h"

#include <atomic>
#include <mutex>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "led_strip.h"
#include "sdkconfig.h"

namespace leds {
namespace {
const char* TAG = "leds";
constexpr int N = CONFIG_MB_LED_COUNT;
constexpr int FRAME_MS = 40;

struct Rgb {
    uint8_t r, g, b;
};

led_strip_handle_t s_strip = nullptr;
std::atomic<Mode> s_mode{Mode::Boot};
std::mutex s_mutex;

enum class Overlay { None, Level, Flash };
Overlay s_overlay = Overlay::None;
int64_t s_overlay_until = 0;
int s_level = 0, s_level_max = 1;
Rgb s_level_color = {255, 255, 255};
Flash s_flash = Flash::Ok;

Rgb scale(Rgb c, int factor /*0..255*/) {
    int f = factor * CONFIG_MB_LED_BRIGHTNESS / 255;
    return {uint8_t(c.r * f / 255), uint8_t(c.g * f / 255), uint8_t(c.b * f / 255)};
}

void put(int i, Rgb c) { led_strip_set_pixel(s_strip, i, c.r, c.g, c.b); }

void fill(Rgb c) {
    for (int i = 0; i < N; ++i) put(i, c);
}

// Laufender Punkt mit Schweif
void spinner(Rgb c, uint32_t t, int speed_ms) {
    int head = (t / speed_ms) % N;
    for (int i = 0; i < N; ++i) {
        int d = (head - i + N) % N;
        int f = d == 0 ? 255 : (d < 4 ? 255 >> (d * 2) : 0);
        put(i, scale(c, f));
    }
}

// Sanftes "Atmen" aller LEDs
void breathe(Rgb c, uint32_t t, int period_ms, int min_f, int max_f) {
    int phase = t % period_ms;
    int half = period_ms / 2;
    int f = phase < half ? phase * 255 / half : (period_ms - phase) * 255 / half;
    fill(scale(c, min_f + (max_f - min_f) * f / 255));
}

void render_base(uint32_t t) {
    switch (s_mode.load()) {
        case Mode::Off: fill({0, 0, 0}); break;
        case Mode::Boot: spinner({0, 80, 255}, t, 40); break;
        case Mode::Setup: breathe({0, 80, 255}, t, 2000, 20, 255); break;
        case Mode::Idle: {
            fill({0, 0, 0});
            put(0, scale({255, 255, 255}, 60));
            break;
        }
        case Mode::PlayingLocal: spinner({0, 255, 60}, t, 160); break;
        case Mode::PlayingSpotify: spinner({30, 215, 96}, t, 160); break;
        case Mode::Paused: fill(scale({255, 140, 0}, 70)); break;
        case Mode::Busy: spinner({255, 255, 255}, t, 50); break;
    }
}

bool render_overlay(int64_t now, uint32_t t) {
    if (s_overlay == Overlay::None || now > s_overlay_until) {
        s_overlay = Overlay::None;
        return false;
    }
    if (s_overlay == Overlay::Level) {
        int lit = s_level_max > 0 ? (s_level * N + s_level_max - 1) / s_level_max : 0;
        for (int i = 0; i < N; ++i) put(i, i < lit ? scale(s_level_color, 255) : Rgb{0, 0, 0});
        return true;
    }
    // Blinken: 3x an/aus
    bool on = (t / 150) % 2 == 0;
    Rgb c = {0, 0, 0};
    switch (s_flash) {
        case Flash::TagUnknown: c = {160, 0, 255}; break;
        case Flash::Error: c = {255, 0, 0}; break;
        case Flash::Ok: c = {0, 255, 0}; break;
        case Flash::BatteryLow: c = {255, 0, 0}; break;
    }
    fill(on ? scale(c, 255) : Rgb{0, 0, 0});
    return true;
}

void task(void*) {
    while (true) {
        int64_t now = esp_timer_get_time();
        uint32_t t = static_cast<uint32_t>(now / 1000);
        {
            std::lock_guard<std::mutex> lock(s_mutex);
            if (!render_overlay(now, t)) render_base(t);
        }
        led_strip_refresh(s_strip);
        vTaskDelay(pdMS_TO_TICKS(FRAME_MS));
    }
}
}  // namespace

esp_err_t init() {
    led_strip_config_t scfg = {};
    scfg.strip_gpio_num = CONFIG_MB_LED_PIN;
    scfg.max_leds = N;
    scfg.led_pixel_format = LED_PIXEL_FORMAT_GRB;
    scfg.led_model = LED_MODEL_WS2812;

    led_strip_rmt_config_t rcfg = {};
    rcfg.clk_src = RMT_CLK_SRC_DEFAULT;
    rcfg.resolution_hz = 10 * 1000 * 1000;

    esp_err_t err = led_strip_new_rmt_device(&scfg, &rcfg, &s_strip);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "LED-Ring: %s", esp_err_to_name(err));
        return err;
    }
    led_strip_clear(s_strip);
    return xTaskCreatePinnedToCore(task, "leds", 3072, nullptr, 2, nullptr, 0) == pdPASS ? ESP_OK : ESP_FAIL;
}

void set_mode(Mode m) { s_mode = m; }

void flash(Flash f) {
    std::lock_guard<std::mutex> lock(s_mutex);
    s_flash = f;
    s_overlay = Overlay::Flash;
    s_overlay_until = esp_timer_get_time() + 900 * 1000;
}

void show_level(int value, int max) {
    std::lock_guard<std::mutex> lock(s_mutex);
    s_level = value;
    s_level_max = max;
    s_level_color = {255, 255, 255};
    s_overlay = Overlay::Level;
    s_overlay_until = esp_timer_get_time() + 1500 * 1000;
}

void show_battery(int percent) {
    std::lock_guard<std::mutex> lock(s_mutex);
    s_level = percent;
    s_level_max = 100;
    s_level_color = percent > 50 ? Rgb{0, 255, 0} : (percent > 20 ? Rgb{255, 160, 0} : Rgb{255, 0, 0});
    s_overlay = Overlay::Level;
    s_overlay_until = esp_timer_get_time() + 2500 * 1000;
}

void off() {
    s_mode = Mode::Off;
    if (s_strip) {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_overlay = Overlay::None;
        led_strip_clear(s_strip);
    }
}
}  // namespace leds

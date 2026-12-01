#include "audio_output.h"

#include <atomic>
#include <cmath>
#include <mutex>

#include "driver/gpio.h"
#include "driver/i2s_std.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#include "util.h"

namespace audio_out {
namespace {
const char* TAG = "audio";
constexpr size_t CHUNK_FRAMES = 256;

i2s_chan_handle_t s_tx = nullptr;
std::mutex s_mutex;                 // schuetzt I2S-Konfiguration und Schreiben
std::atomic<AudioSource> s_owner{AudioSource::None};
std::atomic<int> s_volume{6};
std::atomic<int> s_max_speaker{14};
std::atomic<int> s_max_headphone{8};
std::atomic<bool> s_headphone{false};   // = s_hp_bt || s_hp_jack
std::atomic<bool> s_hp_bt{false};
std::atomic<bool> s_hp_jack{false};
int32_t s_gain_q15[VOLUME_STEPS + 1];
uint32_t s_rate = 44100;
bool s_enabled = false;
int16_t s_buf[CHUNK_FRAMES * 2];
void (*s_rate_listener)(uint32_t) = nullptr;

void build_gain_table() {
    // Stufe 1 = -30 dB, Stufe 20 = 0 dB, dazwischen gleichmaessig in dB (ca. 1,6 dB pro Stufe)
    s_gain_q15[0] = 0;
    for (int i = 1; i <= VOLUME_STEPS; ++i) {
        float db = -30.0f + (i - 1) * (30.0f / (VOLUME_STEPS - 1));
        s_gain_q15[i] = static_cast<int32_t>(std::lround(32767.0 * std::pow(10.0, db / 20.0)));
    }
}

void update_amp() {
    if (CONFIG_MB_AMP_ENABLE < 0) return;
    bool on = s_owner.load() != AudioSource::None && !s_headphone.load();
    gpio_set_level(static_cast<gpio_num_t>(CONFIG_MB_AMP_ENABLE), on ? 1 : 0);
}

// Aufrufer haelt s_mutex
void enable_locked(bool en) {
    if (en == s_enabled) return;
    if (en) {
        i2s_channel_enable(s_tx);
    } else {
        i2s_channel_disable(s_tx);
    }
    s_enabled = en;
}

// Aufrufer haelt s_mutex
void set_rate_locked(uint32_t rate) {
    if (rate == s_rate || rate == 0) return;
    bool was = s_enabled;
    enable_locked(false);
    i2s_std_clk_config_t clk = I2S_STD_CLK_DEFAULT_CONFIG(rate);
    esp_err_t err = i2s_channel_reconfig_std_clock(s_tx, &clk);
    if (err == ESP_OK) {
        s_rate = rate;
        ESP_LOGI(TAG, "Abtastrate %lu Hz", static_cast<unsigned long>(rate));
        if (s_rate_listener) s_rate_listener(rate);
    } else {
        ESP_LOGE(TAG, "Abtastrate %lu nicht moeglich: %s", static_cast<unsigned long>(rate), esp_err_to_name(err));
    }
    enable_locked(was);
}

int current_max() { return s_headphone.load() ? s_max_headphone.load() : s_max_speaker.load(); }
}  // namespace

esp_err_t init() {
    build_gain_table();

    if (CONFIG_MB_AMP_ENABLE >= 0) {
        gpio_hold_dis(static_cast<gpio_num_t>(CONFIG_MB_AMP_ENABLE));  // aus dem Tiefschlaf gehalten
        gpio_config_t io = {};
        io.pin_bit_mask = 1ULL << CONFIG_MB_AMP_ENABLE;
        io.mode = GPIO_MODE_OUTPUT;
        gpio_config(&io);
        gpio_set_level(static_cast<gpio_num_t>(CONFIG_MB_AMP_ENABLE), 0);
    }

    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan.dma_desc_num = 8;
    chan.dma_frame_num = 512;
    esp_err_t err = i2s_new_channel(&chan, &s_tx, nullptr);
    if (err != ESP_OK) return err;

    i2s_std_config_t cfg = {};
    cfg.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(s_rate);
    cfg.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
    cfg.gpio_cfg.mclk = I2S_GPIO_UNUSED;
    cfg.gpio_cfg.bclk = static_cast<gpio_num_t>(CONFIG_MB_I2S_BCLK);
    cfg.gpio_cfg.ws = static_cast<gpio_num_t>(CONFIG_MB_I2S_LRCK);
    cfg.gpio_cfg.dout = static_cast<gpio_num_t>(CONFIG_MB_I2S_DOUT);
    cfg.gpio_cfg.din = I2S_GPIO_UNUSED;
    err = i2s_channel_init_std_mode(s_tx, &cfg);
    if (err != ESP_OK) return err;
    ESP_LOGI(TAG, "I2S bereit");
    return ESP_OK;
}

void set_owner(AudioSource src) {
    AudioSource prev = s_owner.exchange(src);
    if (prev == src) return;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        enable_locked(src != AudioSource::None);
    }
    update_amp();
    ESP_LOGI(TAG, "Quelle: %s", src == AudioSource::None ? "keine" : (src == AudioSource::Local ? "lokal" : "Spotify"));
}

AudioSource owner() { return s_owner.load(); }

size_t write(AudioSource src, const int16_t* pcm, size_t frames, uint8_t channels, uint32_t sample_rate) {
    if (src != s_owner.load() || frames == 0 || (channels != 1 && channels != 2)) {
        // Nicht an der Reihe: Zeit verstreichen lassen, damit der Erzeuger nicht durchdreht
        uint32_t rate = sample_rate ? sample_rate : 44100;
        vTaskDelay(pdMS_TO_TICKS((frames * 1000) / rate + 1));
        return frames;
    }
    std::lock_guard<std::mutex> lock(s_mutex);
    set_rate_locked(sample_rate);
    if (!s_enabled) enable_locked(true);

    const int32_t gain = s_gain_q15[util::clamp_int(s_volume.load(), 0, VOLUME_STEPS)];
    // Lautsprecher: Der MAX98357A spielt mit SD = 3,3 V nur den linken Kanal.
    // Deshalb beide Kanaele mischen; Bluetooth-Kopfhoerer bekommen Stereo.
    const bool mono_mix = channels == 2 && !s_headphone.load();
    size_t done = 0;
    while (done < frames) {
        size_t n = frames - done;
        if (n > CHUNK_FRAMES) n = CHUNK_FRAMES;
        const int16_t* in = pcm + done * channels;
        for (size_t i = 0; i < n; ++i) {
            int32_t l = (int32_t(in[i * channels]) * gain) >> 15;
            int32_t r = channels == 2 ? (int32_t(in[i * 2 + 1]) * gain) >> 15 : l;
            if (mono_mix) l = r = (l + r) / 2;
            s_buf[i * 2] = static_cast<int16_t>(l);
            s_buf[i * 2 + 1] = static_cast<int16_t>(r);
        }
        size_t written = 0;
        esp_err_t err = i2s_channel_write(s_tx, s_buf, n * 4, &written, pdMS_TO_TICKS(500));
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "I2S-Schreibfehler: %s", esp_err_to_name(err));
            break;
        }
        done += written / 4;
        if (written < n * 4) break;
    }
    return done;
}

void set_volume(int level) { s_volume = util::clamp_int(level, 0, current_max()); }

int volume() { return s_volume.load(); }

int max_volume() { return current_max(); }

void set_limits(int max_speaker, int max_headphone) {
    s_max_speaker = util::clamp_int(max_speaker, 1, VOLUME_STEPS);
    s_max_headphone = util::clamp_int(max_headphone, 1, VOLUME_STEPS);
    set_volume(s_volume.load());
}

void set_rate_listener(void (*fn)(uint32_t hz)) {
    s_rate_listener = fn;
    if (fn) fn(s_rate);
}

void set_headphones(bool bluetooth, bool jack) {
    s_hp_bt = bluetooth;
    s_hp_jack = jack;
    s_headphone = bluetooth || jack;
    set_volume(s_volume.load());  // ggf. auf Kopfhoerer-Maximum absenken
    update_amp();
}

bool headphone() { return s_headphone.load(); }
bool headphone_bluetooth() { return s_hp_bt.load(); }
bool headphone_jack() { return s_hp_jack.load(); }
}  // namespace audio_out

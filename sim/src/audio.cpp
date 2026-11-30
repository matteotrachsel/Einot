// I2S-Nachbildung: PCM aus der Firmware geht an
//  - den Lautsprecher des PCs (miniaudio; unter Linux/WSL ueber PulseAudio oder ALSA),
//  - den Browser (Bedienpanel, Knopf "Ton im Browser"), funktioniert immer, auch in WSL ohne WSLg,
//  - eine WAV-Datei oder ins Leere.
// Alle Varianten laufen in Echtzeit, damit die Firmware wie auf dem ESP32 getaktet wird.
//   MB_SIM_AUDIO=miniaudio | browser | wav | null
#include <sys/stat.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include "driver/i2s_std.h"
#include "esp_log.h"
#include "sim.h"

#ifdef MB_SIM_HAVE_MINIAUDIO
#include "miniaudio.h"
#endif

namespace {
const char* TAG = "sim";
using Clock = std::chrono::steady_clock;

enum class Backend { Null, Wav, Speaker, Browser };

struct Channel {
    uint32_t rate = 44100;
    bool enabled = false;
};

Channel s_chan;
Backend s_backend = Backend::Null;
std::mutex s_mutex;

// ---------- Echtzeit-Taktung (alles ausser Lautsprecher)
Clock::time_point s_pace_start;
uint64_t s_pace_frames = 0;
uint32_t s_pace_rate = 0;

void pace(size_t frames, uint32_t rate) {
    if (rate != s_pace_rate || s_pace_frames == 0) {
        s_pace_start = Clock::now();
        s_pace_frames = 0;
        s_pace_rate = rate;
    }
    s_pace_frames += frames;
    auto due = s_pace_start + std::chrono::microseconds(s_pace_frames * 1000000ULL / rate);
    auto ahead = due - Clock::now();
    if (ahead > std::chrono::milliseconds(200)) std::this_thread::sleep_for(ahead - std::chrono::milliseconds(200));
    if (ahead < -std::chrono::milliseconds(500)) {  // Pause/Unterbrechung: neu anfangen
        s_pace_start = Clock::now();
        s_pace_frames = 0;
    }
}

// ---------- Ringpuffer fuer den Browser (5 s Stereo)
constexpr size_t RING_SAMPLES = 44100 * 2 * 5;
std::mutex s_ring_mutex;
std::vector<int16_t> s_ring(RING_SAMPLES);
uint64_t s_ring_total = 0;  // insgesamt geschriebene Samples (Stereo-Werte)
uint32_t s_ring_rate = 44100;
uint32_t s_ring_epoch = std::random_device{}() & 0xFFFFFF;
std::atomic<int64_t> s_browser_last_poll_ms{-100000};

int64_t now_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();
}

bool browser_listening() { return now_ms() - s_browser_last_poll_ms.load() < 1500; }

void ring_write(const int16_t* pcm, size_t samples, uint32_t rate) {
    std::lock_guard<std::mutex> lock(s_ring_mutex);
    if (rate != s_ring_rate) {
        s_ring_rate = rate;
        ++s_ring_epoch;
    }
    for (size_t i = 0; i < samples; ++i) s_ring[(s_ring_total + i) % RING_SAMPLES] = pcm[i];
    s_ring_total += samples;
}

// ---------- WAV-Datei
FILE* s_wav = nullptr;
uint32_t s_wav_bytes = 0;
uint32_t s_wav_rate = 0;

void wav_header(uint32_t rate) {
    if (!s_wav) return;
    uint32_t byte_rate = rate * 4, riff = 36 + s_wav_bytes;
    uint8_t h[44];
    memcpy(h, "RIFF", 4);
    memcpy(h + 4, &riff, 4);
    memcpy(h + 8, "WAVEfmt ", 8);
    uint32_t fmt_len = 16;
    uint16_t pcm = 1, ch = 2, align = 4, bits = 16;
    memcpy(h + 16, &fmt_len, 4);
    memcpy(h + 20, &pcm, 2);
    memcpy(h + 22, &ch, 2);
    memcpy(h + 24, &rate, 4);
    memcpy(h + 28, &byte_rate, 4);
    memcpy(h + 32, &align, 2);
    memcpy(h + 34, &bits, 2);
    memcpy(h + 36, "data", 4);
    memcpy(h + 40, &s_wav_bytes, 4);
    long pos = ftell(s_wav);
    fseek(s_wav, 0, SEEK_SET);
    fwrite(h, 1, 44, s_wav);
    fseek(s_wav, pos < 44 ? 44 : pos, SEEK_SET);
}

void wav_write(const void* data, size_t bytes, uint32_t rate) {
    if (!s_wav) {
        s_wav = fopen(sim::data_path("audio_out.wav").c_str(), "wb");
        s_wav_bytes = 0;
        s_wav_rate = rate;
        wav_header(rate);
    }
    fwrite(data, 1, bytes, s_wav);
    s_wav_bytes += static_cast<uint32_t>(bytes);
    wav_header(s_wav_rate);  // Kopf aktuell halten: Datei ist jederzeit abspielbar
    fflush(s_wav);
}

#ifdef MB_SIM_HAVE_MINIAUDIO
// ---------- Lautsprecher ueber miniaudio
ma_context s_context;
bool s_context_ok = false;
ma_device s_device;
bool s_device_ok = false;
bool s_device_failed = false;
uint32_t s_device_rate = 0;
std::mutex s_spk_mutex;
std::condition_variable s_spk_cv;
std::deque<int16_t> s_spk;  // Stereo verschraenkt
constexpr size_t SPK_MAX = 44100 * 2 / 4;  // ca. 250 ms

void data_callback(ma_device*, void* out, const void*, ma_uint32 frames) {
    auto* o = static_cast<int16_t*>(out);
    std::lock_guard<std::mutex> lock(s_spk_mutex);
    for (ma_uint32 i = 0; i < frames * 2; ++i) {
        if (!s_spk.empty()) {
            o[i] = s_spk.front();
            s_spk.pop_front();
        } else {
            o[i] = 0;
        }
    }
    s_spk_cv.notify_all();
}

void init_context() {
    if (s_context_ok) return;
#if defined(__linux__)
    // WSLg stellt einen PulseAudio-Server bereit; falls die Variable fehlt, selbst setzen
    struct stat st;
    if (!getenv("PULSE_SERVER") && stat("/mnt/wslg/PulseServer", &st) == 0) {
        setenv("PULSE_SERVER", "unix:/mnt/wslg/PulseServer", 0);
    }
    ma_backend backends[] = {ma_backend_pulseaudio, ma_backend_alsa};
    s_context_ok = ma_context_init(backends, 2, nullptr, &s_context) == MA_SUCCESS;
#else
    s_context_ok = ma_context_init(nullptr, 0, nullptr, &s_context) == MA_SUCCESS;
#endif
}

bool open_device(uint32_t rate) {
    if (s_device_ok && s_device_rate == rate) return true;
    if (s_device_failed) return false;
    if (s_device_ok) {
        ma_device_uninit(&s_device);
        s_device_ok = false;
    }
    init_context();
    ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format = ma_format_s16;
    cfg.playback.channels = 2;
    cfg.sampleRate = rate;
    cfg.dataCallback = data_callback;
    bool ok = s_context_ok && ma_device_init(&s_context, &cfg, &s_device) == MA_SUCCESS;
    if (ok && ma_device_start(&s_device) != MA_SUCCESS) {
        ma_device_uninit(&s_device);
        ok = false;
    }
    if (!ok) {
        s_device_failed = true;
        {
            std::lock_guard<std::mutex> lock(sim::mutex());
            sim::state().audio_backend = "kein Lautsprecher gefunden - im Panel 'Ton im Browser' einschalten";
        }
        sim_log('W', TAG, "Kein Audiogeraet gefunden. Ton gibt es im Bedienpanel ueber 'Ton im Browser'.");
#if defined(__linux__)
        sim_log('W', TAG, "Unter WSL fuer Lautsprecher-Ton: 'sudo apt install libpulse0' und in PowerShell 'wsl --update'.");
#endif
        return false;
    }
    s_device_ok = true;
    s_device_rate = rate;
    char name[64];
    snprintf(name, sizeof(name), "Lautsprecher (%s)", ma_get_backend_name(s_context.backend));
    {
        std::lock_guard<std::mutex> lock(sim::mutex());
        sim::state().audio_backend = name;
    }
    sim_log('I', TAG, "Tonausgabe: %s, %u Hz", name, rate);
    return true;
}

void speaker_write(const int16_t* pcm, size_t frames, uint32_t rate) {
    std::unique_lock<std::mutex> lock(s_spk_mutex);
    for (size_t i = 0; i < frames * 2; ++i) {
        while (s_spk.size() >= SPK_MAX) s_spk_cv.wait_for(lock, std::chrono::milliseconds(50));
        s_spk.push_back(pcm[i]);
    }
}
#endif

void choose_backend() {
    static bool done = false;
    if (done) return;
    done = true;
    const char* env = getenv("MB_SIM_AUDIO");
    std::string want = env ? env : "";
#ifdef MB_SIM_HAVE_MINIAUDIO
    if (want.empty() || want == "miniaudio") s_backend = Backend::Speaker;
#else
    if (want.empty()) s_backend = Backend::Browser;
#endif
    if (want == "browser") s_backend = Backend::Browser;
    if (want == "wav") s_backend = Backend::Wav;
    if (want == "null") s_backend = Backend::Null;
    const char* name = s_backend == Backend::Speaker ? "Lautsprecher"
                       : s_backend == Backend::Wav   ? "WAV-Datei sim_data/audio_out.wav"
                       : s_backend == Backend::Browser ? "Browser (im Panel einschalten)"
                                                       : "stumm";
    {
        std::lock_guard<std::mutex> lock(sim::mutex());
        sim::state().audio_backend = name;
    }
    sim_log('I', TAG, "Audioausgabe: %s", name);
}

void update_peak(const int16_t* pcm, size_t samples, double seconds, uint32_t rate) {
    static int peak = 0;
    static double window = 0;
    for (size_t i = 0; i < samples; i += 4) {
        int v = pcm[i] < 0 ? -pcm[i] : pcm[i];
        if (v > peak) peak = v;
    }
    window += seconds;
    std::lock_guard<std::mutex> lock(sim::mutex());
    auto& st = sim::state();
    st.audio_seconds += seconds;
    st.audio_rate = rate;
    st.browser_audio = browser_listening();
    if (window >= 0.2) {
        st.audio_peak = peak;
        peak = 0;
        window = 0;
    }
}
// Gemeinsamer Ausgang fuer Firmware-Ton und Testton
void emit(const int16_t* pcm, size_t frames, uint32_t rate) {
    ring_write(pcm, frames * 2, rate);  // immer: der Browser kann jederzeit zuhoeren

    bool to_speaker = false;
#ifdef MB_SIM_HAVE_MINIAUDIO
    // Hoert der Browser zu, nicht zusaetzlich ueber den Lautsprecher (sonst doppelt)
    to_speaker = s_backend == Backend::Speaker && !browser_listening() && open_device(rate);
    if (to_speaker) speaker_write(pcm, frames, rate);
#endif
    if (s_backend == Backend::Wav) wav_write(pcm, frames * 4, rate);
    if (!to_speaker) pace(frames, rate);

    update_peak(pcm, frames * 2, double(frames) / rate, rate);
}

std::atomic<bool> s_test_running{false};
}  // namespace

namespace sim {
bool play_test_tone() {
    choose_backend();
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        if (s_chan.enabled) return false;  // Firmware spielt gerade: deren Ton reicht als Test
    }
    if (s_test_running.exchange(true)) return false;
    std::thread([] {
        {
            std::lock_guard<std::mutex> lock(sim::mutex());
            sim::state().audio_active = true;
        }
        sim_log('I', TAG, "Testton: drei Toene, 1,5 s");
        constexpr uint32_t rate = 44100;
        constexpr size_t chunk = 1024;
        int16_t buf[chunk * 2];
        const double freqs[] = {523.25, 659.25, 783.99};  // C-E-G
        s_pace_frames = 0;
        for (double f : freqs) {
            const size_t total = rate / 2;
            for (size_t done = 0; done < total; done += chunk) {
                size_t n = std::min(chunk, total - done);
                for (size_t i = 0; i < n; ++i) {
                    size_t k = done + i;
                    double env = std::min(1.0, std::min(k, total - k) / 800.0);  // weich ein/aus
                    auto v = static_cast<int16_t>(9000.0 * env * std::sin(2 * M_PI * f * k / rate));
                    buf[i * 2] = buf[i * 2 + 1] = v;
                }
                emit(buf, n, rate);
            }
        }
        {
            std::lock_guard<std::mutex> lock(sim::mutex());
            sim::state().audio_active = false;
            sim::state().audio_peak = 0;
        }
        s_test_running = false;
    }).detach();
    return true;
}

PcmChunk pcm_since(uint64_t pos, uint32_t epoch) {
    s_browser_last_poll_ms = now_ms();
    PcmChunk c;
    std::lock_guard<std::mutex> lock(s_ring_mutex);
    c.rate = s_ring_rate;
    c.epoch = s_ring_epoch;
    // Neuer Client, neue Abtastrate oder zu weit zurueck: ab jetzt weiter
    if (epoch != s_ring_epoch || pos > s_ring_total || s_ring_total - pos > RING_SAMPLES) pos = s_ring_total;
    uint64_t n = s_ring_total - pos;
    uint64_t max = uint64_t(s_ring_rate) * 2;  // hoechstens 1 s
    if (n > max) {
        pos = s_ring_total - max;
        n = max;
    }
    c.data.resize(n * 2);
    auto* out = reinterpret_cast<int16_t*>(c.data.data());
    for (uint64_t i = 0; i < n; ++i) out[i] = s_ring[(pos + i) % RING_SAMPLES];
    c.next_pos = pos + n;
    return c;
}
}  // namespace sim

esp_err_t i2s_new_channel(const i2s_chan_config_t*, i2s_chan_handle_t* tx, i2s_chan_handle_t* rx) {
    choose_backend();
    *tx = &s_chan;
    if (rx) *rx = nullptr;
    return ESP_OK;
}

esp_err_t i2s_channel_init_std_mode(i2s_chan_handle_t, const i2s_std_config_t* cfg) {
    s_chan.rate = cfg->clk_cfg.sample_rate_hz;
    return ESP_OK;
}

esp_err_t i2s_channel_enable(i2s_chan_handle_t) {
    std::lock_guard<std::mutex> lock(s_mutex);
    if (s_chan.enabled) return ESP_ERR_INVALID_STATE;
    s_chan.enabled = true;
    s_pace_frames = 0;
    std::lock_guard<std::mutex> l2(sim::mutex());
    sim::state().audio_active = true;
    return ESP_OK;
}

esp_err_t i2s_channel_disable(i2s_chan_handle_t) {
    std::lock_guard<std::mutex> lock(s_mutex);
    if (!s_chan.enabled) return ESP_ERR_INVALID_STATE;
    s_chan.enabled = false;
    std::lock_guard<std::mutex> l2(sim::mutex());
    sim::state().audio_active = false;
    sim::state().audio_peak = 0;
    return ESP_OK;
}

esp_err_t i2s_channel_reconfig_std_clock(i2s_chan_handle_t, const i2s_std_clk_config_t* clk) {
    std::lock_guard<std::mutex> lock(s_mutex);
    if (s_chan.enabled) return ESP_ERR_INVALID_STATE;  // wie auf dem ESP32: nur im deaktivierten Zustand
    s_chan.rate = clk->sample_rate_hz;
    return ESP_OK;
}

esp_err_t i2s_channel_write(i2s_chan_handle_t, const void* src, size_t size, size_t* written, TickType_t) {
    sim::freeze_if_sleeping();
    uint32_t rate;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        if (!s_chan.enabled) return ESP_ERR_INVALID_STATE;
        rate = s_chan.rate;
    }
    emit(static_cast<const int16_t*>(src), size / 4, rate);
    *written = size;
    return ESP_OK;
}

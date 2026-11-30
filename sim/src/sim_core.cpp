// Kern der PC-Simulation: Zustand der virtuellen Hardware, Log, Tiefschlaf und Neustart
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <thread>

#include "esp_err.h"
#include "esp_log.h"
#include "sdkconfig.h"
#include "sim.h"

#if defined(__APPLE__)
extern char rtc_section_start __asm("section$start$__DATA$__rtcsim");
extern char rtc_section_end __asm("section$end$__DATA$__rtcsim");
#define RTC_BEGIN (&rtc_section_start)
#define RTC_END (&rtc_section_end)
#else
extern "C" char __start_rtcsim[] __attribute__((weak));
extern "C" char __stop_rtcsim[] __attribute__((weak));
#define RTC_BEGIN (static_cast<char*>(__start_rtcsim))
#define RTC_END (static_cast<char*>(__stop_rtcsim))
#endif

namespace sim {
namespace {
std::mutex s_mutex;
State s_state;
std::string s_data_dir;
std::atomic<int> s_wake{0};
std::atomic<bool> s_ext1{false};
std::atomic<uint64_t> s_timer_us{0};
int s_argc = 0;
char** s_argv = nullptr;
const auto s_start = std::chrono::steady_clock::now();

int env_int(const char* name, int def) {
    const char* v = getenv(name);
    return v && *v ? atoi(v) : def;
}
}  // namespace

std::mutex& mutex() { return s_mutex; }
State& state() { return s_state; }

const std::string& data_dir() {
    if (s_data_dir.empty()) s_data_dir = "sim_data";  // muss zu MB_SD_ROOT ("sim_data/sd") passen
    return s_data_dir;
}

std::string data_path(const std::string& name) { return data_dir() + "/" + name; }

int firmware_http_port() { return env_int("MB_SIM_HTTP_PORT", 8080); }
int panel_http_port() { return env_int("MB_SIM_PANEL_PORT", 8081); }
bool fast_standby() { return env_int("MB_SIM_FAST_STANDBY", 0) != 0; }

void set_argv(int argc, char** argv) {
    s_argc = argc;
    s_argv = argv;
}

// ---------------------------------------------------------------- Zustand speichern/laden
void save_state() {
    std::lock_guard<std::mutex> lock(s_mutex);
    std::ofstream f(data_path("sim_state.txt"));
    f << "tag=" << s_state.tag_on_reader << "\n";
    for (const auto& h : s_state.headsets) f << "headset=" << h.mac << "|" << (h.on ? 1 : 0) << "\n";
    f << "battery=" << s_state.battery_mv << "\n";
    for (const auto& fig : s_state.figures) f << "figure=" << fig.uid << "|" << fig.label << "\n";
}

void load_state() {
    std::lock_guard<std::mutex> lock(s_mutex);
    s_state.figures.clear();
    s_state.headsets = {{"00:1b:66:a1:10:01", "Kinderkopfhoerer", true}, {"00:1b:66:a1:10:02", "Papas Kopfhoerer", false}};
    std::ifstream f(data_path("sim_state.txt"));
    std::string line;
    while (std::getline(f, line)) {
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        if (k == "tag") s_state.tag_on_reader = v;
        else if (k == "headset") {
            size_t bar = v.find('|');
            for (auto& h : s_state.headsets) {
                if (h.mac == v.substr(0, bar)) h.on = bar != std::string::npos && v.substr(bar + 1) == "1";
            }
        }
        else if (k == "battery") s_state.battery_mv = atoi(v.c_str());
        else if (k == "figure") {
            size_t bar = v.find('|');
            Figure fig;
            fig.uid = v.substr(0, bar);
            fig.label = bar == std::string::npos ? fig.uid : v.substr(bar + 1);
            if (fig.uid.size() == 16) s_state.figures.push_back(fig);
        }
    }
    if (s_state.figures.empty()) {
        for (int i = 1; i <= 6; ++i) {
            char uid[17];
            snprintf(uid, sizeof(uid), "E0040150000000%02d", i);
            s_state.figures.push_back({uid, "Figur " + std::to_string(i)});
        }
    }
    s_state.leds.assign(CONFIG_MB_LED_COUNT, Rgb{});
}

// ---------------------------------------------------------------- Bedienung
void press_button(const std::string& which, int hold_ms) {
    std::thread([which, hold_ms] {
        auto set = [&](bool v) {
            std::lock_guard<std::mutex> lock(s_mutex);
            if (which == "play") s_state.btn_play = v;
            else if (which == "next") s_state.btn_next = v;
            else if (which == "prev") s_state.btn_prev = v;
        };
        set(true);
        std::this_thread::sleep_for(std::chrono::milliseconds(hold_ms));
        set(false);
    }).detach();
}

void place_figure(const std::string& uid) {
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_state.tag_on_reader = uid;
    }
    save_state();
}

void remove_figure() {
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_state.tag_on_reader.clear();
    }
    save_state();
}

void turn_encoder(int detents) {
    std::lock_guard<std::mutex> lock(s_mutex);
    s_state.encoder_count += detents * CONFIG_MB_ENC_STEPS_PER_DETENT;
}

// ---------------------------------------------------------------- Schlaf und Neustart
Wake wake_cause() { return static_cast<Wake>(s_wake.load()); }
void set_wake_cause(Wake w) { s_wake = static_cast<int>(w); }
void configure_ext1_wakeup(bool enabled) { s_ext1 = enabled; }
void configure_timer_wakeup(uint64_t us) { s_timer_us = us; }

void freeze_if_sleeping() {
    bool sleeping;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        sleeping = s_state.sleeping;
    }
    while (sleeping) std::this_thread::sleep_for(std::chrono::hours(1));
}

void restore_rtc_memory() {
    if (!RTC_BEGIN || !RTC_END || RTC_END <= RTC_BEGIN) return;
    std::ifstream f(data_path("rtc.bin"), std::ios::binary);
    if (!f) return;
    std::string data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    size_t size = static_cast<size_t>(RTC_END - RTC_BEGIN);
    if (data.size() == size) memcpy(RTC_BEGIN, data.data(), size);
}

static void save_rtc_memory() {
    if (!RTC_BEGIN || !RTC_END || RTC_END <= RTC_BEGIN) return;
    std::ofstream f(data_path("rtc.bin"), std::ios::binary | std::ios::trunc);
    f.write(RTC_BEGIN, RTC_END - RTC_BEGIN);
}

void restart_process(Wake cause) {
    save_rtc_memory();
    save_state();
    fflush(stdout);
    const char* arg = cause == Wake::Timer ? "--wake=timer" : (cause == Wake::Button ? "--wake=button" : "--wake=none");
    std::vector<char*> args;
    args.push_back(s_argv[0]);
    args.push_back(const_cast<char*>(arg));
    args.push_back(nullptr);
    execvp(s_argv[0], args.data());
    perror("Neustart der Simulation fehlgeschlagen");
    _exit(1);
}

void enter_deep_sleep() {
    uint64_t timer_us = s_timer_us.load();
    if (fast_standby() && timer_us > 0 && timer_us < 5000000) timer_us = 5000000;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_state.sleeping = true;
        s_state.audio_active = false;
        for (auto& l : s_state.leds) l = Rgb{};
    }
    // Nur beim Einschlafen melden, nicht bei jeder kurzen Timer-Abfrage im Schlaf
    if (wake_cause() != Wake::Timer) {
        sim_log('I', "sim", "Tiefschlaf (Wecken: %s%s)", s_ext1 ? "Play-Taste" : "", timer_us ? ", Figur alle paar Sekunden pruefen" : "");
    }
    auto start = std::chrono::steady_clock::now();
    while (true) {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        Wake cause = Wake::None;
        {
            std::lock_guard<std::mutex> lock(s_mutex);
            if (s_ext1 && s_state.btn_play) cause = Wake::Button;
        }
        auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start);
        if (cause == Wake::None && timer_us && uint64_t(elapsed.count()) >= timer_us) cause = Wake::Timer;
        if (cause != Wake::None) restart_process(cause);
    }
}
}  // namespace sim

// ---------------------------------------------------------------- Log und Fehler (C-Schnittstelle)
extern "C" void sim_log(char level, const char* tag, const char* fmt, ...) {
    char msg[768];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - sim::s_start).count();
    char line[900];
    snprintf(line, sizeof(line), "%c (%6lld) %s: %s", level, static_cast<long long>(ms), tag, msg);
    const char* color = level == 'E' ? "\033[31m" : (level == 'W' ? "\033[33m" : (strcmp(tag, "sim") == 0 ? "\033[36m" : ""));
    static std::mutex out_mutex;
    {
        std::lock_guard<std::mutex> lock(out_mutex);
        if (isatty(1) && *color) printf("%s%s\033[0m\n", color, line);
        else printf("%s\n", line);
        fflush(stdout);
    }
    std::lock_guard<std::mutex> lock(sim::mutex());
    auto& log = sim::state().log;
    log.push_back(line);
    while (log.size() > 200) log.pop_front();
}

const char* esp_err_to_name(esp_err_t err) {
    switch (err) {
        case ESP_OK: return "ESP_OK";
        case ESP_FAIL: return "ESP_FAIL";
        case ESP_ERR_NO_MEM: return "ESP_ERR_NO_MEM";
        case ESP_ERR_INVALID_ARG: return "ESP_ERR_INVALID_ARG";
        case ESP_ERR_INVALID_STATE: return "ESP_ERR_INVALID_STATE";
        case ESP_ERR_INVALID_SIZE: return "ESP_ERR_INVALID_SIZE";
        case ESP_ERR_NOT_FOUND: return "ESP_ERR_NOT_FOUND";
        case ESP_ERR_NOT_SUPPORTED: return "ESP_ERR_NOT_SUPPORTED";
        case ESP_ERR_TIMEOUT: return "ESP_ERR_TIMEOUT";
        case ESP_ERR_INVALID_RESPONSE: return "ESP_ERR_INVALID_RESPONSE";
        case ESP_ERR_NVS_NOT_FOUND: return "ESP_ERR_NVS_NOT_FOUND";
        default: return "ESP_ERR_?";
    }
}

void sim_error_check_failed(esp_err_t err, const char* file, int line, const char* expr) {
    sim_log('E', "sim", "ESP_ERROR_CHECK fehlgeschlagen: %s (%s) in %s:%d", expr, esp_err_to_name(err), file, line);
    abort();
}

extern "C" const char* sim_spotify_api_base(void) {
    const char* v = getenv("MB_SIM_SPOTIFY_API");
    return v && *v ? v : "https://api.spotify.com/v1";
}

extern "C" const char* sim_spotify_accounts_base(void) {
    const char* v = getenv("MB_SIM_SPOTIFY_ACCOUNTS");
    return v && *v ? v : "https://accounts.spotify.com";
}

// Nachbildung des Bluetooth-Koprozessors (ESP32 mit bt_bridge/) samt zwei virtuellen Kopfhoerern.
// Die Firmware spricht ueber UART_NUM_1 mit ihm, genau wie auf der Platine; EN schaltet ihn ein.
// Der Ton kommt in der Simulation weiter aus dem PC: "verbunden" heisst nur, dass die Firmware
// auf Kopfhoerer umschaltet (Verstaerker aus, Kopfhoerer-Lautstaerke, Stereo).
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <mutex>
#include <string>
#include <thread>

#include "driver/uart.h"
#include "esp_log.h"
#include "sim.h"

namespace {
const char* TAG = "sim-bt";
using Clock = std::chrono::steady_clock;

std::mutex s_m;
std::condition_variable s_cv;
std::deque<char> s_to_fw;     // Modul -> Firmware
std::string s_from_fw;        // angefangene Zeile Firmware -> Modul
bool s_powered = false;
uint64_t s_generation = 0;    // erhoeht sich bei jedem Aus/Ein: alte verzoegerte Antworten verfallen
std::string s_connected;      // MAC der verbundenen Kopfhoerer

void set_display(const std::string& st) {
    std::lock_guard<std::mutex> lock(sim::mutex());
    sim::state().bt_state = st;
    sim::state().bt_connected = s_connected;
    sim::state().bt_powered = s_powered;
}

// Aufrufer haelt s_m
void emit_locked(const std::string& line) {
    for (char c : line) s_to_fw.push_back(c);
    s_to_fw.push_back('\n');
    s_cv.notify_all();
}

// Antwort nach ms Millisekunden, sofern das Modul inzwischen nicht aus/ein geschaltet wurde.
// Aufrufer haelt s_m.
template <typename F>
void later(int ms, F fn) {
    uint64_t gen = s_generation;
    std::thread([ms, fn, gen] {
        std::this_thread::sleep_for(std::chrono::milliseconds(ms));
        std::lock_guard<std::mutex> lock(s_m);
        if (gen == s_generation && s_powered) fn();
    }).detach();
}

bool headset_on(const std::string& mac, std::string* name = nullptr) {
    std::lock_guard<std::mutex> lock(sim::mutex());
    for (const auto& h : sim::state().headsets) {
        if (h.mac == mac) {
            if (name) *name = h.name;
            return h.on;
        }
    }
    return false;
}

// Aufrufer haelt s_m
void command_locked(const std::string& line) {
    std::string cmd = line.substr(0, line.find(' '));
    std::string arg = line.find(' ') == std::string::npos ? "" : line.substr(line.find(' ') + 1);
    if (cmd == "HELLO") {
        emit_locked("READY bt_bridge-sim 1.0");
    } else if (cmd == "SCAN") {
        emit_locked("LOG Suche gestartet");
        later(1500, [] {
            std::vector<sim::Headset> hs;
            {
                std::lock_guard<std::mutex> lock(sim::mutex());
                hs = sim::state().headsets;
            }
            int rssi = -48;
            for (const auto& h : hs) {
                if (h.on) emit_locked("FOUND " + h.mac + " " + std::to_string(rssi) + " " + h.name);
                rssi -= 17;
            }
        });
        later(4000, [] { emit_locked("SCAN_END"); });
    } else if (cmd == "CONNECT") {
        emit_locked("STATE connecting " + arg);
        set_display("verbindet");
        later(1200, [arg] {
            std::string name;
            if (headset_on(arg, &name)) {
                s_connected = arg;
                emit_locked("STATE connected " + arg);
                set_display("verbunden mit " + name);
                sim_log('I', TAG, "Kopfhoerer '%s' verbunden", name.c_str());
            } else {
                emit_locked("ERR Kopfhoerer " + arg + " nicht erreichbar");
                emit_locked("STATE disconnected " + arg);
                set_display("bereit");
            }
        });
    } else if (cmd == "DISCONNECT") {
        s_connected.clear();
        emit_locked("STATE idle");
        set_display("bereit");
    } else if (cmd == "FORGET") {
        emit_locked("LOG Kopplung " + arg + " geloescht");
    } else if (cmd == "RATE") {
        // die echte Firmware rechnet auf 44,1 kHz um; hier nichts zu tun
    } else {
        emit_locked("ERR unbekannter Befehl: " + line);
    }
}
}  // namespace

namespace sim {
void bt_set_power(bool on) {
    std::lock_guard<std::mutex> lock(s_m);
    if (on == s_powered) return;
    s_powered = on;
    ++s_generation;
    s_connected.clear();
    s_from_fw.clear();
    s_to_fw.clear();
    set_display(on ? "startet" : "aus");
    if (on) {
        sim_log('I', TAG, "Bluetooth-Modul eingeschaltet");
        later(400, [] {
            emit_locked("READY bt_bridge-sim 1.0");
            set_display("bereit");
        });
    }
}

void bt_headset_power(const std::string& mac, bool on) {
    {
        std::lock_guard<std::mutex> lock(mutex());
        for (auto& h : state().headsets) {
            if (h.mac == mac) h.on = on;
        }
    }
    save_state();
    std::lock_guard<std::mutex> lock(s_m);
    if (!on && s_connected == mac && s_powered) {
        s_connected.clear();
        emit_locked("STATE disconnected " + mac);
        set_display("bereit");
        sim_log('I', TAG, "Kopfhoerer ausgeschaltet: Verbindung getrennt");
    }
}

bool bt_headset_key(const std::string& key) {
    std::lock_guard<std::mutex> lock(s_m);
    if (!s_powered || s_connected.empty()) return false;
    emit_locked("KEY " + key);
    return true;
}
}  // namespace sim

// ======================================================================== UART
esp_err_t uart_driver_install(uart_port_t, int, int, int, void*, int) { return ESP_OK; }
esp_err_t uart_param_config(uart_port_t, const uart_config_t*) { return ESP_OK; }
esp_err_t uart_set_pin(uart_port_t, int, int, int, int) { return ESP_OK; }

int uart_write_bytes(uart_port_t port, const void* data, size_t len) {
    if (port != UART_NUM_1) return static_cast<int>(len);
    std::lock_guard<std::mutex> lock(s_m);
    if (!s_powered) return static_cast<int>(len);  // Modul im Reset: Bytes verpuffen
    const char* p = static_cast<const char*>(data);
    for (size_t i = 0; i < len; ++i) {
        if (p[i] == '\n') {
            std::string line = s_from_fw;
            s_from_fw.clear();
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (!line.empty()) command_locked(line);
        } else {
            s_from_fw.push_back(p[i]);
        }
    }
    return static_cast<int>(len);
}

int uart_read_bytes(uart_port_t port, void* buf, uint32_t len, TickType_t ticks) {
    sim::freeze_if_sleeping();
    if (port != UART_NUM_1) {
        std::this_thread::sleep_for(std::chrono::milliseconds(ticks));
        return 0;
    }
    std::unique_lock<std::mutex> lock(s_m);
    s_cv.wait_for(lock, std::chrono::milliseconds(ticks), [] { return !s_to_fw.empty(); });
    uint32_t n = 0;
    auto* out = static_cast<char*>(buf);
    while (n < len && !s_to_fw.empty()) {
        out[n++] = s_to_fw.front();
        s_to_fw.pop_front();
    }
    return static_cast<int>(n);
}

esp_err_t uart_flush_input(uart_port_t) {
    std::lock_guard<std::mutex> lock(s_m);
    s_to_fw.clear();
    return ESP_OK;
}

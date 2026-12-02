#include "bt_link.h"

#include <algorithm>
#include <cstdio>
#include <mutex>

#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "events.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#include "settings.h"
#include "util.h"

namespace bt_link {
namespace {
const char* TAG = "bt";
constexpr uart_port_t PORT = UART_NUM_1;
constexpr int64_t READY_TIMEOUT_US = 5LL * 1000000;    // Modul bootet in ca. 1 s
constexpr int64_t RECONNECT_US = 15LL * 1000000;       // Kopfhoerer evtl. spaeter eingeschaltet
constexpr int64_t SCAN_TIMEOUT_US = 30LL * 1000000;    // Sicherung, falls SCAN_END fehlt
constexpr size_t MAX_FOUND = 12;

std::mutex s_mutex;
Status s_st;
bool s_scan_wanted = false;     // Suche angefordert, Modul muss dafuer laufen
bool s_scan_sent = false;
int64_t s_scan_started_us = 0;
int64_t s_started_us = 0;       // Zeitpunkt EN = HIGH
int64_t s_last_hello_us = 0;
int64_t s_next_connect_us = 0;
uint32_t s_rate = 44100;
bool s_uart_ok = false;

int64_t now_us() { return esp_timer_get_time(); }

bool have_module() { return CONFIG_MB_BT_EN >= 0; }

void set_en(bool on) {
    if (!have_module()) return;
    gpio_set_level(static_cast<gpio_num_t>(CONFIG_MB_BT_EN), on ? 1 : 0);
}

void send(const std::string& line) {
    if (!s_uart_ok) return;
    std::string l = line + "\n";
    uart_write_bytes(PORT, l.data(), l.size());
}

bool want_on_locked() { return !s_st.paired_mac.empty() || s_scan_wanted; }

void power_on_locked() {
    ESP_LOGI(TAG, "Bluetooth-Modul einschalten");
    uart_flush_input(PORT);
    set_en(true);
    s_st.state = State::Starting;
    s_st.error.clear();
    s_started_us = now_us();
    s_last_hello_us = 0;
    s_scan_sent = false;
}

void power_off_locked() {
    if (s_st.state == State::Connected) events::post(EvType::HeadphoneChanged, 0);
    if (s_st.state != State::Off && s_st.state != State::NoModule) ESP_LOGI(TAG, "Bluetooth-Modul aus");
    set_en(false);
    if (s_st.state != State::NoModule) s_st.state = State::Off;
    s_st.scanning = false;
}

void send_connect_locked() {
    if (s_st.paired_mac.empty()) return;
    send("CONNECT " + s_st.paired_mac);
    s_st.state = State::Connecting;
    s_next_connect_us = now_us() + RECONNECT_US;
}

void handle_key(const std::string& key) {
    if (key == "play" || key == "pause" || key == "playpause") events::post(EvType::BtnPlayPause);
    else if (key == "stop") events::post(EvType::BtnPlayLong);
    else if (key == "next") events::post(EvType::BtnNext);
    else if (key == "prev") events::post(EvType::BtnPrev);
    else if (key == "volup") events::post(EvType::VolumeDelta, 1);
    else if (key == "voldown") events::post(EvType::VolumeDelta, -1);
}

void handle_line_locked(const std::string& line) {
    util::BtLine m;
    if (!util::parse_bt_line(line, m)) {
        ESP_LOGW(TAG, "Unbekannte Zeile vom Modul: %s", line.c_str());
        return;
    }
    if (m.kind == "READY") {
        bool first = s_st.state == State::Starting;
        s_st.version = m.text;
        if (first) {
            ESP_LOGI(TAG, "Modul bereit: %s", m.text.c_str());
            s_st.state = State::Idle;
            char buf[24];
            snprintf(buf, sizeof(buf), "RATE %lu", static_cast<unsigned long>(s_rate));
            send(buf);
            s_next_connect_us = 0;
        }
    } else if (m.kind == "STATE") {
        State prev = s_st.state;
        if (m.word == "connected") {
            s_st.state = State::Connected;
            if (prev != State::Connected) {
                ESP_LOGI(TAG, "Kopfhoerer verbunden: %s", m.mac.c_str());
                events::post(EvType::HeadphoneChanged, 1);
            }
        } else if (m.word == "connecting") {
            s_st.state = State::Connecting;
        } else {  // idle, disconnected
            s_st.state = State::Idle;
            if (prev == State::Connected) {
                ESP_LOGI(TAG, "Kopfhoerer getrennt");
                events::post(EvType::HeadphoneChanged, 0);
                s_next_connect_us = now_us() + 3LL * 1000000;  // kurz danach wieder versuchen
            }
        }
    } else if (m.kind == "FOUND") {
        auto it = std::find_if(s_st.found.begin(), s_st.found.end(), [&](const Device& d) { return d.mac == m.mac; });
        if (it == s_st.found.end()) {
            if (s_st.found.size() < MAX_FOUND) s_st.found.push_back({m.mac, m.text, m.number});
        } else {
            it->rssi = m.number;
            if (!m.text.empty()) it->name = m.text;
        }
    } else if (m.kind == "SCAN_END") {
        s_st.scanning = false;
        s_scan_wanted = false;
        ESP_LOGI(TAG, "Suche fertig: %u Geraete", static_cast<unsigned>(s_st.found.size()));
    } else if (m.kind == "KEY") {
        handle_key(m.word);
    } else if (m.kind == "ERR") {
        ESP_LOGW(TAG, "Modul: %s", m.text.c_str());
        s_st.error = m.text;
    } else if (m.kind == "LOG") {
        ESP_LOGI(TAG, "Modul: %s", m.text.c_str());
    }
}

void step_locked() {
    int64_t now = now_us();
    bool want = want_on_locked();
    if (!want) {
        if (s_st.state != State::Off && s_st.state != State::NoModule) power_off_locked();
        return;
    }
    switch (s_st.state) {
        case State::Off:
            power_on_locked();
            break;
        case State::NoModule:
            break;  // erst nach neuer Anforderung wieder versuchen (start_scan/pair)
        case State::Starting:
            if (now - s_started_us > READY_TIMEOUT_US) {
                ESP_LOGE(TAG, "Bluetooth-Modul antwortet nicht");
                s_st.error = "Bluetooth-Modul antwortet nicht (bestueckt und bt_bridge geflasht?)";
                set_en(false);
                s_st.state = State::NoModule;
                s_st.scanning = false;
                s_scan_wanted = false;
            } else if (now - s_last_hello_us > 500000 && now - s_started_us > 300000) {
                send("HELLO");
                s_last_hello_us = now;
            }
            break;
        case State::Idle:
        case State::Connecting:
        case State::Connected:
            if (s_scan_wanted && !s_scan_sent) {
                send("SCAN");
                s_scan_sent = true;
                s_scan_started_us = now;
            }
            if (s_st.scanning && now - s_scan_started_us > SCAN_TIMEOUT_US) {
                s_st.scanning = false;
                s_scan_wanted = false;
            }
            // Waehrend der Suche nicht verbinden: beides gleichzeitig vertraegt das Modul schlecht
            if (s_st.state == State::Idle && !s_st.scanning && !s_st.paired_mac.empty() && now >= s_next_connect_us) {
                send_connect_locked();
            }
            break;
    }
}

void task(void*) {
    std::string line;
    uint8_t buf[128];
    while (true) {
        int n = s_uart_ok ? uart_read_bytes(PORT, buf, sizeof(buf), pdMS_TO_TICKS(100)) : 0;
        if (!s_uart_ok) vTaskDelay(pdMS_TO_TICKS(100));
        std::lock_guard<std::mutex> lock(s_mutex);
        for (int i = 0; i < n; ++i) {
            char c = static_cast<char>(buf[i]);
            if (c == '\n') {
                if (!line.empty()) handle_line_locked(line);
                line.clear();
            } else if (line.size() < 200) {
                line.push_back(c);
            }
        }
        step_locked();
    }
}
}  // namespace

void hold_in_reset() {
    if (!have_module()) return;
    const auto pin = static_cast<gpio_num_t>(CONFIG_MB_BT_EN);
    // Erst LOW konfigurieren, dann den Halt aus dem Tiefschlaf loesen: EN bleibt durchgehend LOW
    gpio_config_t io = {};
    io.pin_bit_mask = 1ULL << CONFIG_MB_BT_EN;
    io.mode = GPIO_MODE_OUTPUT;
    gpio_config(&io);
    gpio_set_level(pin, 0);
    gpio_hold_dis(pin);
}

esp_err_t init(const std::string& paired_mac, const std::string& paired_name) {
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_st.paired_mac = paired_mac;
        s_st.paired_name = paired_name;
    }
    if (!have_module()) {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_st.state = State::NoModule;
        return ESP_OK;
    }
    hold_in_reset();
    uart_config_t cfg = {};
    cfg.baud_rate = CONFIG_MB_BT_UART_BAUD;
    cfg.data_bits = UART_DATA_8_BITS;
    cfg.parity = UART_PARITY_DISABLE;
    cfg.stop_bits = UART_STOP_BITS_1;
    cfg.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    cfg.source_clk = UART_SCLK_DEFAULT;
    esp_err_t err = uart_driver_install(PORT, 1024, 1024, 0, nullptr, 0);
    if (err == ESP_OK) err = uart_param_config(PORT, &cfg);
    if (err == ESP_OK) err = uart_set_pin(PORT, CONFIG_MB_BT_UART_TX, CONFIG_MB_BT_UART_RX, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "UART: %s", esp_err_to_name(err));
        return err;
    }
    s_uart_ok = true;
    return xTaskCreatePinnedToCore(task, "bt_link", 4096, nullptr, 4, nullptr, 0) == pdPASS ? ESP_OK : ESP_FAIL;
}

void start_scan() {
    std::lock_guard<std::mutex> lock(s_mutex);
    if (s_st.state == State::NoModule && have_module()) s_st.state = State::Off;  // neuer Versuch
    s_st.found.clear();
    s_st.scanning = true;
    s_scan_wanted = true;
    s_scan_sent = false;
    s_scan_started_us = now_us();
}

esp_err_t pair(const std::string& mac, const std::string& name) {
    if (!util::is_bt_mac(mac)) return ESP_ERR_INVALID_ARG;
    Settings c = settings::get();
    c.bt_mac = mac;
    c.bt_name = name.substr(0, 48);
    esp_err_t err = settings::save(c);
    if (err != ESP_OK) return err;
    std::lock_guard<std::mutex> lock(s_mutex);
    bool other = !s_st.paired_mac.empty() && s_st.paired_mac != mac;
    s_st.paired_mac = c.bt_mac;
    s_st.paired_name = c.bt_name;
    if (s_st.state == State::NoModule && have_module()) s_st.state = State::Off;
    if (s_st.state == State::Connected || s_st.state == State::Connecting) {
        if (other || s_st.state == State::Connecting) send("DISCONNECT");
        if (s_st.state == State::Connected && other) events::post(EvType::HeadphoneChanged, 0);
        if (other || s_st.state == State::Connecting) s_st.state = State::Idle;
    }
    s_next_connect_us = 0;
    return ESP_OK;
}

void forget() {
    Settings c = settings::get();
    std::string mac = c.bt_mac;
    c.bt_mac.clear();
    c.bt_name.clear();
    settings::save(c);
    std::lock_guard<std::mutex> lock(s_mutex);
    if (!mac.empty() && s_st.state != State::Off && s_st.state != State::NoModule) {
        send("DISCONNECT");
        send("FORGET " + mac);
    }
    s_st.paired_mac.clear();
    s_st.paired_name.clear();
    // Das Modul geht im naechsten Schritt aus (nichts mehr gekoppelt); FORGET ist bis dahin gesendet.
}

void set_sample_rate(uint32_t hz) {
    if (hz == 0) return;
    std::lock_guard<std::mutex> lock(s_mutex);
    if (hz == s_rate) return;
    s_rate = hz;
    if (s_st.state == State::Idle || s_st.state == State::Connecting || s_st.state == State::Connected) {
        char buf[24];
        snprintf(buf, sizeof(buf), "RATE %lu", static_cast<unsigned long>(hz));
        send(buf);
    }
}

bool connected() {
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_st.state == State::Connected;
}

Status status() {
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_st;
}

const char* state_name(State s) {
    switch (s) {
        case State::Off: return "off";
        case State::Starting: return "starting";
        case State::Idle: return "idle";
        case State::Connecting: return "connecting";
        case State::Connected: return "connected";
        case State::NoModule: return "no_module";
    }
    return "?";
}
}  // namespace bt_link

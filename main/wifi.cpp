#include "wifi.h"

#include <cstdint>
#include <cstring>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

namespace wifi {
namespace {
const char* TAG = "wifi";
constexpr EventBits_t BIT_CONNECTED = BIT0;
constexpr const char* AP_SSID = "Musikbox-Setup";
constexpr const char* AP_PASS = "musikbox";  // mind. 8 Zeichen fuer WPA2

EventGroupHandle_t s_events = nullptr;
esp_netif_t* s_sta = nullptr;
esp_netif_t* s_ap = nullptr;
esp_timer_handle_t s_fallback_timer = nullptr;
bool s_have_sta = false;
volatile bool s_ap_active = false;
int s_retry = 0;

void start_setup_ap() {
    if (s_ap_active) return;
    wifi_config_t ap = {};
    strncpy(reinterpret_cast<char*>(ap.ap.ssid), AP_SSID, sizeof(ap.ap.ssid) - 1);
    ap.ap.ssid_len = strlen(AP_SSID);
    strncpy(reinterpret_cast<char*>(ap.ap.password), AP_PASS, sizeof(ap.ap.password) - 1);
    ap.ap.channel = 1;
    ap.ap.max_connection = 2;
    ap.ap.authmode = WIFI_AUTH_WPA2_PSK;
    esp_wifi_set_mode(s_have_sta ? WIFI_MODE_APSTA : WIFI_MODE_AP);
    esp_wifi_set_config(WIFI_IF_AP, &ap);
    s_ap_active = true;
    ESP_LOGW(TAG, "Einrichtungs-WLAN '%s' aktiv (Passwort '%s'), http://192.168.4.1", AP_SSID, AP_PASS);
}

void fallback_cb(void*) {
    if (!(xEventGroupGetBits(s_events) & BIT_CONNECTED)) start_setup_ap();
}

void on_event(void*, esp_event_base_t base, int32_t id, void* data) {
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (s_have_sta) esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        xEventGroupClearBits(s_events, BIT_CONNECTED);
        if (!s_have_sta) return;
        auto* ev = static_cast<wifi_event_sta_disconnected_t*>(data);
        ++s_retry;
        if (s_retry <= 3 || s_retry % 10 == 0) {
            ESP_LOGW(TAG, "Verbindung getrennt (Grund %d), neuer Versuch", ev ? ev->reason : -1);
        }
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        auto* ev = static_cast<ip_event_got_ip_t*>(data);
        ESP_LOGI(TAG, "Verbunden, IP " IPSTR, IP2STR(&ev->ip_info.ip));
        s_retry = 0;
        xEventGroupSetBits(s_events, BIT_CONNECTED);
    }
}
}  // namespace

esp_err_t init(const std::string& ssid, const std::string& pass, const std::string& hostname) {
    s_events = xEventGroupCreate();
    esp_err_t err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return err;
    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return err;

    s_sta = esp_netif_create_default_wifi_sta();
    s_ap = esp_netif_create_default_wifi_ap();
    esp_netif_set_hostname(s_sta, hostname.c_str());

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &on_event, nullptr, nullptr));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &on_event, nullptr, nullptr));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));

    s_have_sta = !ssid.empty();
    if (s_have_sta) {
        wifi_config_t sta = {};
        strncpy(reinterpret_cast<char*>(sta.sta.ssid), ssid.c_str(), sizeof(sta.sta.ssid) - 1);
        strncpy(reinterpret_cast<char*>(sta.sta.password), pass.c_str(), sizeof(sta.sta.password) - 1);
        sta.sta.threshold.authmode = pass.empty() ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;
        sta.sta.pmf_cfg.capable = true;
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta));
    } else {
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    }
    ESP_ERROR_CHECK(esp_wifi_start());
    // Kein Stromsparmodus: sonst stocken Streams; im Leerlauf schlaeft ohnehin die ganze Box
    esp_wifi_set_ps(WIFI_PS_NONE);

    if (!s_have_sta) {
        start_setup_ap();
    } else {
        esp_timer_create_args_t targs = {};
        targs.callback = &fallback_cb;
        targs.name = "wifi_fallback";
        esp_timer_create(&targs, &s_fallback_timer);
        esp_timer_start_once(s_fallback_timer, 30ULL * 1000 * 1000);
    }
    return ESP_OK;
}

bool connected() { return s_events && (xEventGroupGetBits(s_events) & BIT_CONNECTED); }

bool wait_connected(uint32_t timeout_ms) {
    if (!s_events) return false;
    TickType_t ticks = timeout_ms == UINT32_MAX ? portMAX_DELAY : pdMS_TO_TICKS(timeout_ms);
    EventBits_t bits = xEventGroupWaitBits(s_events, BIT_CONNECTED, pdFALSE, pdTRUE, ticks);
    return bits & BIT_CONNECTED;
}

bool setup_ap_active() { return s_ap_active; }

std::string ip() {
    esp_netif_ip_info_t info = {};
    esp_netif_t* nif = connected() ? s_sta : s_ap;
    if (!nif || esp_netif_get_ip_info(nif, &info) != ESP_OK) return "";
    char buf[16];
    snprintf(buf, sizeof(buf), IPSTR, IP2STR(&info.ip));
    return buf;
}

int rssi() {
    wifi_ap_record_t rec = {};
    if (esp_wifi_sta_get_ap_info(&rec) != ESP_OK) return 0;
    return rec.rssi;
}

void stop() {
    if (s_fallback_timer) esp_timer_stop(s_fallback_timer);
    esp_wifi_disconnect();
    esp_wifi_stop();
}
}  // namespace wifi

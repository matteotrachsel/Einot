#include "settings.h"

#include <mutex>

#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"

namespace settings {
namespace {
const char* TAG = "settings";
const char* NS = "musikbox";
std::mutex s_mutex;
Settings s_settings;

std::string read_str(nvs_handle_t h, const char* key, const std::string& def) {
    size_t len = 0;
    if (nvs_get_str(h, key, nullptr, &len) != ESP_OK || len == 0) return def;
    std::string v(len, '\0');
    if (nvs_get_str(h, key, v.data(), &len) != ESP_OK) return def;
    v.resize(len - 1);  // abschliessendes '\0' entfernen
    return v;
}

uint8_t read_u8(nvs_handle_t h, const char* key, uint8_t def) {
    uint8_t v;
    return nvs_get_u8(h, key, &v) == ESP_OK ? v : def;
}

uint16_t read_u16(nvs_handle_t h, const char* key, uint16_t def) {
    uint16_t v;
    return nvs_get_u16(h, key, &v) == ESP_OK ? v : def;
}
}  // namespace

esp_err_t init() {
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS wird neu formatiert");
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    if (err != ESP_OK) return err;

    nvs_handle_t h;
    err = nvs_open(NS, NVS_READONLY, &h);
    std::lock_guard<std::mutex> lock(s_mutex);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        s_settings = Settings{};  // erster Start: Standardwerte
        return ESP_OK;
    }
    if (err != ESP_OK) return err;

    Settings def;
    s_settings.wifi_ssid = read_str(h, "wifi_ssid", def.wifi_ssid);
    s_settings.wifi_pass = read_str(h, "wifi_pass", def.wifi_pass);
    s_settings.device_name = read_str(h, "dev_name", def.device_name);
    s_settings.spotify_client_id = read_str(h, "sp_client", def.spotify_client_id);
    s_settings.volume_start = read_u8(h, "vol_start", def.volume_start);
    s_settings.volume_max_speaker = read_u8(h, "vol_max_sp", def.volume_max_speaker);
    s_settings.volume_max_headphone = read_u8(h, "vol_max_hp", def.volume_max_headphone);
    s_settings.idle_sleep_min = read_u16(h, "idle_min", def.idle_sleep_min);
    s_settings.bt_mac = read_str(h, "bt_mac", def.bt_mac);
    s_settings.bt_name = read_str(h, "bt_name", def.bt_name);
    nvs_close(h);
    return ESP_OK;
}

Settings get() {
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_settings;
}

esp_err_t save(const Settings& s) {
    nvs_handle_t h;
    esp_err_t err = nvs_open(NS, NVS_READWRITE, &h);
    if (err != ESP_OK) return err;
    // Erster Fehler bricht ab und wird gemeldet
    if (err == ESP_OK) err = nvs_set_str(h, "wifi_ssid", s.wifi_ssid.c_str());
    if (err == ESP_OK) err = nvs_set_str(h, "wifi_pass", s.wifi_pass.c_str());
    if (err == ESP_OK) err = nvs_set_str(h, "dev_name", s.device_name.c_str());
    if (err == ESP_OK) err = nvs_set_str(h, "sp_client", s.spotify_client_id.c_str());
    if (err == ESP_OK) err = nvs_set_u8(h, "vol_start", s.volume_start);
    if (err == ESP_OK) err = nvs_set_u8(h, "vol_max_sp", s.volume_max_speaker);
    if (err == ESP_OK) err = nvs_set_u8(h, "vol_max_hp", s.volume_max_headphone);
    if (err == ESP_OK) err = nvs_set_u16(h, "idle_min", s.idle_sleep_min);
    if (err == ESP_OK) err = nvs_set_str(h, "bt_mac", s.bt_mac.c_str());
    if (err == ESP_OK) err = nvs_set_str(h, "bt_name", s.bt_name.c_str());
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    if (err == ESP_OK) {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_settings = s;
    } else {
        ESP_LOGE(TAG, "Speichern fehlgeschlagen: %s", esp_err_to_name(err));
    }
    return err;
}

std::string get_secret(const char* key) {
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK) return {};
    std::string v = read_str(h, key, "");
    nvs_close(h);
    return v;
}

esp_err_t set_secret(const char* key, const std::string& value) {
    nvs_handle_t h;
    esp_err_t err = nvs_open(NS, NVS_READWRITE, &h);
    if (err != ESP_OK) return err;
    err = nvs_set_str(h, key, value.c_str());
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    return err;
}

esp_err_t erase_secret(const char* key) {
    nvs_handle_t h;
    esp_err_t err = nvs_open(NS, NVS_READWRITE, &h);
    if (err != ESP_OK) return err;
    err = nvs_erase_key(h, key);
    if (err == ESP_ERR_NVS_NOT_FOUND) err = ESP_OK;
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    return err;
}
}  // namespace settings

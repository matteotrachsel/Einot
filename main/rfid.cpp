#include "rfid.h"

#include <mutex>

#include "driver/gpio.h"
#include "esp_log.h"
#include "events.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "pn5180.h"
#include "sdkconfig.h"
#include "util.h"

namespace rfid {
namespace {
const char* TAG = "rfid";
PN5180 s_reader;
bool s_ok = false;
std::mutex s_mutex;  // schuetzt s_reader und s_current
std::string s_current;

bool read_uid(std::string& uid_hex) {
    uint8_t uid[8];
    esp_err_t err = s_reader.rf_on();
    if (err == ESP_OK) {
        vTaskDelay(pdMS_TO_TICKS(3));  // Tag mit Energie versorgen
        err = s_reader.inventory(uid);
    }
    s_reader.rf_off();  // Feld nur kurz einschalten: spart viel Strom
    if (err == ESP_OK) {
        uid_hex = util::uid_to_hex(uid, sizeof(uid), true);
        return true;
    }
    if (err != ESP_ERR_NOT_FOUND && err != ESP_ERR_INVALID_RESPONSE) {
        ESP_LOGD(TAG, "Lesefehler: %s", esp_err_to_name(err));
    }
    return false;
}

void task(void*) {
    int misses = 0;
    int errors = 0;
    while (true) {
        std::string uid;
        bool found;
        {
            std::lock_guard<std::mutex> lock(s_mutex);
            found = read_uid(uid);
        }
        std::string previous;
        {
            std::lock_guard<std::mutex> lock(s_mutex);
            previous = s_current;
        }

        if (found) {
            misses = 0;
            errors = 0;
            if (uid != previous) {
                if (!previous.empty()) events::post(EvType::TagRemoved, 0, previous.c_str());
                {
                    std::lock_guard<std::mutex> lock(s_mutex);
                    s_current = uid;
                }
                ESP_LOGI(TAG, "Tag aufgelegt: %s", uid.c_str());
                events::post(EvType::TagPlaced, 0, uid.c_str());
            }
        } else if (!previous.empty()) {
            // Mehrere Fehllesungen abwarten, damit kurzes Wackeln nicht pausiert
            if (++misses >= CONFIG_MB_RFID_REMOVE_MISSES) {
                {
                    std::lock_guard<std::mutex> lock(s_mutex);
                    s_current.clear();
                }
                ESP_LOGI(TAG, "Tag entfernt: %s", previous.c_str());
                events::post(EvType::TagRemoved, 0, previous.c_str());
                misses = 0;
            }
        } else if (++errors > 200) {
            // Lange nichts gelesen: Chip vorsorglich neu initialisieren
            std::lock_guard<std::mutex> lock(s_mutex);
            s_reader.reset();
            s_reader.setup_iso15693();
            errors = 0;
        }
        vTaskDelay(pdMS_TO_TICKS(CONFIG_MB_RFID_POLL_MS));
    }
}
}  // namespace

esp_err_t init() {
    // Im Tiefschlaf wird RST auf LOW gehalten; Halten vor dem Start loesen
    gpio_hold_dis(static_cast<gpio_num_t>(CONFIG_MB_PN5180_RST));
    PN5180::Pins pins = {CONFIG_MB_PN5180_SCK,  CONFIG_MB_PN5180_MOSI, CONFIG_MB_PN5180_MISO,
                         CONFIG_MB_PN5180_NSS,  CONFIG_MB_PN5180_BUSY, CONFIG_MB_PN5180_RST};
    esp_err_t err = s_reader.begin(pins);
    s_ok = err == ESP_OK;
    if (!s_ok) ESP_LOGE(TAG, "PN5180 nicht bereit: %s", esp_err_to_name(err));
    return err;
}

esp_err_t start_task() {
    if (!s_ok) return ESP_ERR_INVALID_STATE;
    return xTaskCreatePinnedToCore(task, "rfid", 4096, nullptr, 4, nullptr, 0) == pdPASS ? ESP_OK : ESP_FAIL;
}

bool probe_once(std::string& uid_hex) {
    if (!s_ok) return false;
    std::lock_guard<std::mutex> lock(s_mutex);
    return read_uid(uid_hex);
}

std::string current_uid() {
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_current;
}

void power_down() {
    std::lock_guard<std::mutex> lock(s_mutex);
    s_reader.power_down();
}
}  // namespace rfid

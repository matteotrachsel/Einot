#include "power.h"

#include <cstring>

#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/rtc_io.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "sdkconfig.h"

namespace power {
namespace {
const char* TAG = "power";
RTC_DATA_ATTR uint32_t s_standby_wakeups = 0;
RTC_DATA_ATTR char s_ignored_uid[24] = {0};
RTC_DATA_ATTR int s_saved_volume = -1;

adc_oneshot_unit_handle_t s_adc = nullptr;
adc_cali_handle_t s_cali = nullptr;
adc_channel_t s_channel;

struct Point {
    int mv, pct;
};

#if CONFIG_MB_BAT_LIFEPO4
// LiFePO4 unter leichter Last (Richtwerte; flache Kurve, daher grob)
const Point CURVE[] = {{3400, 100}, {3300, 80}, {3250, 50}, {3200, 20}, {3000, 5}, {2800, 0}};
constexpr int CRITICAL_MV = 2900;
#else
const Point CURVE[] = {{4150, 100}, {3950, 75}, {3800, 50}, {3700, 25}, {3500, 5}, {3300, 0}};
constexpr int CRITICAL_MV = 3350;
#endif

int interpolate(int mv) {
    const int n = sizeof(CURVE) / sizeof(CURVE[0]);
    if (mv >= CURVE[0].mv) return 100;
    if (mv <= CURVE[n - 1].mv) return 0;
    for (int i = 1; i < n; ++i) {
        if (mv >= CURVE[i].mv) {
            const Point& hi = CURVE[i - 1];
            const Point& lo = CURVE[i];
            return lo.pct + (mv - lo.mv) * (hi.pct - lo.pct) / (hi.mv - lo.mv);
        }
    }
    return 0;
}
}  // namespace

WakeReason wake_reason() {
    switch (esp_sleep_get_wakeup_cause()) {
        case ESP_SLEEP_WAKEUP_UNDEFINED: return WakeReason::PowerOn;
        case ESP_SLEEP_WAKEUP_EXT1: return WakeReason::Button;
        case ESP_SLEEP_WAKEUP_TIMER: return WakeReason::TagPoll;
        default: return WakeReason::Other;
    }
}

esp_err_t init_battery() {
    if (CONFIG_MB_BAT_ADC_GPIO < 0) return ESP_OK;
    adc_unit_t unit;
    esp_err_t err = adc_oneshot_io_to_channel(CONFIG_MB_BAT_ADC_GPIO, &unit, &s_channel);
    if (err != ESP_OK || unit != ADC_UNIT_1) {
        ESP_LOGE(TAG, "GPIO %d ist kein ADC1-Pin", CONFIG_MB_BAT_ADC_GPIO);
        return ESP_ERR_INVALID_ARG;
    }
    adc_oneshot_unit_init_cfg_t ucfg = {};
    ucfg.unit_id = ADC_UNIT_1;
    err = adc_oneshot_new_unit(&ucfg, &s_adc);
    if (err != ESP_OK) return err;
    adc_oneshot_chan_cfg_t ccfg = {};
    ccfg.atten = ADC_ATTEN_DB_12;
    ccfg.bitwidth = ADC_BITWIDTH_DEFAULT;
    adc_oneshot_config_channel(s_adc, s_channel, &ccfg);

    adc_cali_curve_fitting_config_t cal = {};
    cal.unit_id = ADC_UNIT_1;
    cal.chan = s_channel;
    cal.atten = ADC_ATTEN_DB_12;
    cal.bitwidth = ADC_BITWIDTH_DEFAULT;
    if (adc_cali_create_scheme_curve_fitting(&cal, &s_cali) != ESP_OK) {
        ESP_LOGW(TAG, "ADC-Kalibrierung nicht verfuegbar, Werte ungenau");
        s_cali = nullptr;
    }
    return ESP_OK;
}

int battery_mv() {
    if (!s_adc) return -1;
    int sum = 0;
    for (int i = 0; i < 8; ++i) {
        int raw = 0, mv = 0;
        adc_oneshot_read(s_adc, s_channel, &raw);
        if (s_cali) {
            adc_cali_raw_to_voltage(s_cali, raw, &mv);
        } else {
            mv = raw * 3100 / 4095;
        }
        sum += mv;
    }
    return (sum / 8) * CONFIG_MB_BAT_DIVIDER_X100 / 100;
}

int battery_percent() {
    int mv = battery_mv();
    return mv < 0 ? -1 : interpolate(mv);
}

bool battery_critical() {
    int mv = battery_mv();
    return mv > 0 && mv < CRITICAL_MV;
}

void reset_standby_counter() { s_standby_wakeups = 0; }

void set_ignored_uid(const char* uid) {
    strncpy(s_ignored_uid, uid ? uid : "", sizeof(s_ignored_uid) - 1);
    s_ignored_uid[sizeof(s_ignored_uid) - 1] = '\0';
}

const char* ignored_uid() { return s_ignored_uid; }

void clear_ignored_uid() { s_ignored_uid[0] = '\0'; }

void save_volume(int level) { s_saved_volume = level; }

int saved_volume() { return s_saved_volume; }

bool standby_polling_allowed() {
    uint64_t slept_ms = uint64_t(s_standby_wakeups) * CONFIG_MB_STANDBY_POLL_MS;
    return slept_ms < uint64_t(CONFIG_MB_STANDBY_POLL_HOURS) * 3600ULL * 1000ULL;
}

void rail_5v(bool on) {
    if (CONFIG_MB_PWR_5V_ENABLE < 0) return;
    const auto pin = static_cast<gpio_num_t>(CONFIG_MB_PWR_5V_ENABLE);
    static bool configured = false;
    if (!configured) {
        gpio_hold_dis(pin);  // aus dem Tiefschlaf gehalten
        gpio_config_t io = {};
        io.pin_bit_mask = 1ULL << CONFIG_MB_PWR_5V_ENABLE;
        io.mode = GPIO_MODE_OUTPUT;
        gpio_config(&io);
        configured = true;
    }
    gpio_set_level(pin, on ? 1 : 0);
    if (on) vTaskDelay(pdMS_TO_TICKS(3));  // Wandler-Anlauf und Ladestrom der Kondensatoren
}

void deep_sleep(bool poll_tags) {
    // Bluetooth-Modul im Reset halten, dann 5-V-Schiene aus: LED-Ring, PN5180-Sender und
    // Bluetooth-Modul ziehen im Schlaf keinen Strom
    if (CONFIG_MB_BT_EN >= 0) {
        gpio_set_level(static_cast<gpio_num_t>(CONFIG_MB_BT_EN), 0);
        gpio_hold_en(static_cast<gpio_num_t>(CONFIG_MB_BT_EN));
    }
    if (CONFIG_MB_PWR_5V_ENABLE >= 0) {
        rail_5v(false);
        gpio_hold_en(static_cast<gpio_num_t>(CONFIG_MB_PWR_5V_ENABLE));
    }
    // Verstaerker und PN5180 im Schlaf sicher aus halten
    if (CONFIG_MB_AMP_ENABLE >= 0) {
        gpio_set_level(static_cast<gpio_num_t>(CONFIG_MB_AMP_ENABLE), 0);
        gpio_hold_en(static_cast<gpio_num_t>(CONFIG_MB_AMP_ENABLE));
    }
    gpio_set_level(static_cast<gpio_num_t>(CONFIG_MB_PN5180_RST), 0);
    gpio_hold_en(static_cast<gpio_num_t>(CONFIG_MB_PN5180_RST));
    gpio_deep_sleep_hold_en();

    // Kopfhoerer-Erkennung: Pull-up aus, sonst fliesst ohne Stecker Strom ueber den Schaltkontakt
    if (CONFIG_MB_HP_DET >= 0) {
        const auto det = static_cast<gpio_num_t>(CONFIG_MB_HP_DET);
        gpio_pullup_dis(det);
        rtc_gpio_pullup_dis(det);
    }

    // Play-Taste weckt immer (aktiv LOW, interner Pull-up bleibt im Schlaf an)
    const auto btn = static_cast<gpio_num_t>(CONFIG_MB_BTN_PLAY);
    rtc_gpio_pullup_en(btn);
    rtc_gpio_pulldown_dis(btn);
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
    esp_sleep_enable_ext1_wakeup(1ULL << CONFIG_MB_BTN_PLAY, ESP_EXT1_WAKEUP_ANY_LOW);

    if (poll_tags && standby_polling_allowed()) {
        ++s_standby_wakeups;
        esp_sleep_enable_timer_wakeup(uint64_t(CONFIG_MB_STANDBY_POLL_MS) * 1000ULL);
    } else {
        ESP_LOGI(TAG, "Schlaf: nur noch per Taste aufwecken");
    }
    esp_deep_sleep_start();
}
}  // namespace power

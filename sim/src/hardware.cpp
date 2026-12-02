// Virtuelle Peripherie: GPIO, SPI mit PN5180-Chipmodell, Drehgeber (PCNT), Akku-ADC, LED-Ring.
//
// Das PN5180-Modell antwortet auf die echten SPI-Befehle des Firmware-Treibers (pn5180.cpp),
// inklusive BUSY-Handshake, IRQ-Register und ISO-15693-Inventory. So wird der Treiber
// selbst mitgetestet, nicht nur die Logik darueber.
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include "driver/gpio.h"
#include "driver/pulse_cnt.h"
#include "driver/rtc_io.h"
#include "driver/spi_master.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "led_strip.h"
#include "sdkconfig.h"
#include "sim.h"

// ======================================================================== PN5180-Modell
namespace {
class Pn5180Model {
public:
    // Firmware sendet einen Befehl (NSS ist LOW)
    void command(const uint8_t* tx, size_t len) {
        std::lock_guard<std::mutex> lock(m_);
        if (len == 0) return;
        busy_ = true;  // Chip verarbeitet, bis NSS wieder HIGH ist
        switch (tx[0]) {
            case 0x00: write_reg(tx[1], le32(tx + 2)); break;                       // WRITE_REGISTER
            case 0x01: write_reg(tx[1], regs_[tx[1]] | le32(tx + 2)); break;        // OR_MASK
            case 0x02: write_reg(tx[1], regs_[tx[1]] & le32(tx + 2)); break;        // AND_MASK
            case 0x04: respond32(read_reg(tx[1])); break;                           // READ_REGISTER
            case 0x07: read_eeprom(tx[1], tx[2]); break;                            // READ_EEPROM
            case 0x09: send_data(tx + 2, len - 2); break;                           // SEND_DATA
            case 0x0A: response_ = rx_data_; break;                                 // READ_DATA
            case 0x11: break;                                                       // LOAD_RF_CONFIG
            case 0x16: rf_on_ = true; irq_ |= IRQ_RFON; break;                       // RF_ON
            case 0x17: rf_on_ = false; irq_ |= IRQ_RFOFF; break;                     // RF_OFF
            default: break;
        }
    }

    // Firmware holt eine Antwort ab (NSS ist LOW, sie taktet 0xFF)
    void read(uint8_t* rx, size_t len) {
        std::lock_guard<std::mutex> lock(m_);
        busy_ = true;
        for (size_t i = 0; i < len; ++i) rx[i] = i < response_.size() ? response_[i] : 0xFF;
    }

    void nss(int level) {
        std::lock_guard<std::mutex> lock(m_);
        if (level == 1) busy_ = false;  // nach der Uebertragung wird der Chip wieder frei
    }

    void reset_pin(int level) {
        std::lock_guard<std::mutex> lock(m_);
        if (level == 0) {
            in_reset_ = true;
            return;
        }
        if (in_reset_) {
            in_reset_ = false;
            memset(regs_, 0, sizeof(regs_));
            irq_ = IRQ_IDLE;
            rf_on_ = false;
            transceive_ = false;
            busy_ = false;
        }
    }

    int busy() {
        std::lock_guard<std::mutex> lock(m_);
        return busy_ ? 1 : 0;
    }

private:
    static constexpr uint32_t IRQ_RX = 1u << 0, IRQ_TX = 1u << 1, IRQ_IDLE = 1u << 2, IRQ_RFOFF = 1u << 8,
                              IRQ_RFON = 1u << 9, IRQ_RX_SOF_DET = 1u << 14;

    static uint32_t le32(const uint8_t* p) {
        return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
    }

    void respond32(uint32_t v) { response_ = {uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24)}; }

    void write_reg(uint8_t reg, uint32_t v) {
        if (reg >= 0x40) return;
        if (reg == 0x03) {  // IRQ_CLEAR
            irq_ &= ~v;
            return;
        }
        regs_[reg] = v;
        if (reg == 0x00) transceive_ = (v & 0x07) == 0x03;  // SYSTEM_CONFIG: Transceive gestartet
    }

    uint32_t read_reg(uint8_t reg) {
        switch (reg) {
            case 0x02: return irq_;                                     // IRQ_STATUS
            case 0x13: return static_cast<uint32_t>(rx_data_.size());   // RX_STATUS (Laenge)
            case 0x1D: return transceive_ ? (1u << 24) : 0;             // RF_STATUS: WAIT_TRANSMIT
            default: return reg < 0x40 ? regs_[reg] : 0;
        }
    }

    void read_eeprom(uint8_t addr, uint8_t len) {
        response_.assign(len, 0);
        if (addr == 0x12 && len >= 2) {  // Firmware-Version 4.1
            response_[0] = 1;
            response_[1] = 4;
        }
    }

    void send_data(const uint8_t* data, size_t len) {
        transceive_ = false;
        rx_data_.clear();
        irq_ |= IRQ_TX;
        std::string uid;
        {
            std::lock_guard<std::mutex> lock(sim::mutex());
            uid = sim::state().tag_on_reader;
        }
        bool inventory = len == 3 && data[0] == 0x26 && data[1] == 0x01 && data[2] == 0x00;
        if (!rf_on_ || !inventory || uid.size() != 16) return;  // kein Tag antwortet
        // Antwort: Flags 0, DSFID 0, UID mit dem niederwertigsten Byte zuerst
        rx_data_ = {0x00, 0x00};
        for (int i = 7; i >= 0; --i) rx_data_.push_back(static_cast<uint8_t>(std::stoi(uid.substr(i * 2, 2), nullptr, 16)));
        irq_ |= IRQ_RX_SOF_DET | IRQ_RX;
    }

    std::mutex m_;
    uint32_t regs_[0x40] = {};
    uint32_t irq_ = 0;
    bool busy_ = false, rf_on_ = false, transceive_ = false, in_reset_ = false;
    std::vector<uint8_t> response_, rx_data_;
};

Pn5180Model s_pn5180;
}  // namespace

// ======================================================================== GPIO
esp_err_t gpio_config(const gpio_config_t*) { return ESP_OK; }

esp_err_t gpio_set_level(gpio_num_t pin, uint32_t level) {
    if (pin == CONFIG_MB_PN5180_NSS) s_pn5180.nss(level ? 1 : 0);
    else if (pin == CONFIG_MB_PN5180_RST) s_pn5180.reset_pin(level ? 1 : 0);
    else if (pin == CONFIG_MB_BT_EN) sim::bt_set_power(level != 0);
    else if (pin == CONFIG_MB_AMP_ENABLE) {
        std::lock_guard<std::mutex> lock(sim::mutex());
        sim::state().amp_on = level != 0;
    }
    return ESP_OK;
}

int gpio_get_level(gpio_num_t pin) {
    if (pin == CONFIG_MB_PN5180_BUSY) return s_pn5180.busy();
    std::lock_guard<std::mutex> lock(sim::mutex());
    const auto& st = sim::state();
    if (pin == CONFIG_MB_BTN_PLAY) return st.btn_play ? 0 : 1;   // Tasten sind aktiv LOW
    if (pin == CONFIG_MB_BTN_NEXT) return st.btn_next ? 0 : 1;
    if (pin == CONFIG_MB_BTN_PREV) return st.btn_prev ? 0 : 1;
    if (pin == CONFIG_MB_HP_DET) return st.jack ? 1 : 0;      // Schaltkontakt oeffnet beim Einstecken
    return 1;
}

esp_err_t gpio_hold_en(gpio_num_t) { return ESP_OK; }
esp_err_t gpio_hold_dis(gpio_num_t) { return ESP_OK; }
void gpio_deep_sleep_hold_en() {}
esp_err_t gpio_pullup_en(gpio_num_t) { return ESP_OK; }
esp_err_t gpio_pullup_dis(gpio_num_t) { return ESP_OK; }
esp_err_t gpio_set_drive_capability(gpio_num_t, gpio_drive_cap_t) { return ESP_OK; }
esp_err_t rtc_gpio_pullup_en(gpio_num_t) { return ESP_OK; }
esp_err_t rtc_gpio_pullup_dis(gpio_num_t) { return ESP_OK; }
esp_err_t rtc_gpio_pulldown_dis(gpio_num_t) { return ESP_OK; }

// ======================================================================== SPI
esp_err_t spi_bus_initialize(spi_host_device_t, const spi_bus_config_t*, int) { return ESP_OK; }

esp_err_t spi_bus_add_device(spi_host_device_t, const spi_device_interface_config_t*, spi_device_handle_t* out) {
    static int dummy;
    *out = &dummy;
    return ESP_OK;
}

esp_err_t spi_device_polling_transmit(spi_device_handle_t, spi_transaction_t* t) {
    size_t bytes = t->length / 8;
    if (t->rx_buffer) {
        s_pn5180.read(static_cast<uint8_t*>(t->rx_buffer), bytes);
    } else {
        s_pn5180.command(static_cast<const uint8_t*>(t->tx_buffer), bytes);
    }
    return ESP_OK;
}

// ======================================================================== Drehgeber (PCNT)
esp_err_t pcnt_new_unit(const pcnt_unit_config_t*, pcnt_unit_handle_t* out) {
    static int dummy;
    *out = &dummy;
    return ESP_OK;
}
esp_err_t pcnt_unit_set_glitch_filter(pcnt_unit_handle_t, const pcnt_glitch_filter_config_t*) { return ESP_OK; }
esp_err_t pcnt_new_channel(pcnt_unit_handle_t, const pcnt_chan_config_t*, pcnt_channel_handle_t* out) {
    static int dummy;
    *out = &dummy;
    return ESP_OK;
}
esp_err_t pcnt_channel_set_edge_action(pcnt_channel_handle_t, pcnt_channel_edge_action_t, pcnt_channel_edge_action_t) { return ESP_OK; }
esp_err_t pcnt_channel_set_level_action(pcnt_channel_handle_t, pcnt_channel_level_action_t, pcnt_channel_level_action_t) { return ESP_OK; }
esp_err_t pcnt_unit_enable(pcnt_unit_handle_t) { return ESP_OK; }
esp_err_t pcnt_unit_start(pcnt_unit_handle_t) { return ESP_OK; }

esp_err_t pcnt_unit_clear_count(pcnt_unit_handle_t) {
    std::lock_guard<std::mutex> lock(sim::mutex());
    sim::state().encoder_count = 0;
    return ESP_OK;
}

esp_err_t pcnt_unit_get_count(pcnt_unit_handle_t, int* out) {
    std::lock_guard<std::mutex> lock(sim::mutex());
    *out = sim::state().encoder_count;
    return ESP_OK;
}

// ======================================================================== Akku (ADC)
esp_err_t adc_oneshot_io_to_channel(int, adc_unit_t* unit, adc_channel_t* ch) {
    *unit = ADC_UNIT_1;
    *ch = 0;
    return ESP_OK;
}
esp_err_t adc_oneshot_new_unit(const adc_oneshot_unit_init_cfg_t*, adc_oneshot_unit_handle_t* out) {
    static int dummy;
    *out = &dummy;
    return ESP_OK;
}
esp_err_t adc_oneshot_config_channel(adc_oneshot_unit_handle_t, adc_channel_t, const adc_oneshot_chan_cfg_t*) { return ESP_OK; }

esp_err_t adc_oneshot_read(adc_oneshot_unit_handle_t, adc_channel_t, int* raw) {
    std::lock_guard<std::mutex> lock(sim::mutex());
    // Spannungsteiler: am Pin liegt die Akkuspannung geteilt durch den Teilerfaktor
    *raw = sim::state().battery_mv * 100 / CONFIG_MB_BAT_DIVIDER_X100;
    return ESP_OK;
}

esp_err_t adc_cali_create_scheme_curve_fitting(const adc_cali_curve_fitting_config_t*, adc_cali_handle_t* out) {
    static int dummy;
    *out = &dummy;
    return ESP_OK;
}

esp_err_t adc_cali_raw_to_voltage(adc_cali_handle_t, int raw, int* mv) {
    *mv = raw;  // Modell liefert bereits Millivolt
    return ESP_OK;
}

// ======================================================================== LED-Ring
namespace {
std::vector<sim::Rgb> s_pixels;
std::mutex s_pixel_mutex;
}

esp_err_t led_strip_new_rmt_device(const led_strip_config_t* cfg, const led_strip_rmt_config_t*, led_strip_handle_t* out) {
    s_pixels.assign(cfg->max_leds, sim::Rgb{});
    static int dummy;
    *out = &dummy;
    return ESP_OK;
}

esp_err_t led_strip_set_pixel(led_strip_handle_t, uint32_t i, uint32_t r, uint32_t g, uint32_t b) {
    std::lock_guard<std::mutex> lock(s_pixel_mutex);
    if (i < s_pixels.size()) s_pixels[i] = {uint8_t(r), uint8_t(g), uint8_t(b)};
    return ESP_OK;
}

esp_err_t led_strip_refresh(led_strip_handle_t) {
    std::vector<sim::Rgb> copy;
    {
        std::lock_guard<std::mutex> lock(s_pixel_mutex);
        copy = s_pixels;
    }
    std::lock_guard<std::mutex> lock(sim::mutex());
    if (!sim::state().sleeping) sim::state().leds = copy;
    return ESP_OK;
}

esp_err_t led_strip_clear(led_strip_handle_t h) {
    {
        std::lock_guard<std::mutex> lock(s_pixel_mutex);
        for (auto& p : s_pixels) p = sim::Rgb{};
    }
    return led_strip_refresh(h);
}

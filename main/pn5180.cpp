#include "pn5180.h"

#include <cstring>

#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace {
const char* TAG = "pn5180";

// Befehle (Datenblatt Kap. 11.4)
constexpr uint8_t CMD_WRITE_REGISTER = 0x00;
constexpr uint8_t CMD_WRITE_REGISTER_OR_MASK = 0x01;
constexpr uint8_t CMD_WRITE_REGISTER_AND_MASK = 0x02;
constexpr uint8_t CMD_READ_REGISTER = 0x04;
constexpr uint8_t CMD_READ_EEPROM = 0x07;
constexpr uint8_t CMD_SEND_DATA = 0x09;
constexpr uint8_t CMD_READ_DATA = 0x0A;
constexpr uint8_t CMD_LOAD_RF_CONFIG = 0x11;
constexpr uint8_t CMD_RF_ON = 0x16;
constexpr uint8_t CMD_RF_OFF = 0x17;

// Register
constexpr uint8_t REG_SYSTEM_CONFIG = 0x00;
constexpr uint8_t REG_IRQ_STATUS = 0x02;
constexpr uint8_t REG_IRQ_CLEAR = 0x03;
constexpr uint8_t REG_RX_STATUS = 0x13;
constexpr uint8_t REG_RF_STATUS = 0x1D;

// IRQ-Bits
constexpr uint32_t IRQ_RX = 1u << 0;
constexpr uint32_t IRQ_TX = 1u << 1;
constexpr uint32_t IRQ_IDLE = 1u << 2;
constexpr uint32_t IRQ_RFOFF = 1u << 8;
constexpr uint32_t IRQ_RFON = 1u << 9;
constexpr uint32_t IRQ_RX_SOF_DET = 1u << 14;
constexpr uint32_t IRQ_ALL = 0x000FFFFF;

// EEPROM
constexpr uint8_t EEPROM_FIRMWARE_VERSION = 0x12;

// RF-Konfiguration ISO 15693, ASK 100 %, 26 kbit/s
constexpr uint8_t RF_CFG_ISO15693_TX = 0x0D;
constexpr uint8_t RF_CFG_ISO15693_RX = 0x8D;

// Transceive-Zustand in RF_STATUS Bits 24..26
constexpr uint32_t TS_WAIT_TRANSMIT = 1;
}  // namespace

esp_err_t PN5180::begin(const Pins& pins, spi_host_device_t host) {
    pins_ = pins;

    gpio_config_t out = {};
    out.pin_bit_mask = (1ULL << pins.nss) | (1ULL << pins.rst);
    out.mode = GPIO_MODE_OUTPUT;
    gpio_config(&out);
    gpio_set_level(static_cast<gpio_num_t>(pins.nss), 1);
    gpio_set_level(static_cast<gpio_num_t>(pins.rst), 1);

    gpio_config_t in = {};
    in.pin_bit_mask = 1ULL << pins.busy;
    in.mode = GPIO_MODE_INPUT;
    gpio_config(&in);

    spi_bus_config_t bus = {};
    bus.sclk_io_num = pins.sck;
    bus.mosi_io_num = pins.mosi;
    bus.miso_io_num = pins.miso;
    bus.quadwp_io_num = -1;
    bus.quadhd_io_num = -1;
    bus.max_transfer_sz = 512;
    esp_err_t err = spi_bus_initialize(host, &bus, SPI_DMA_CH_AUTO);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return err;

    spi_device_interface_config_t devcfg = {};
    devcfg.clock_speed_hz = 4 * 1000 * 1000;  // PN5180 erlaubt bis 7 MHz
    devcfg.mode = 0;
    devcfg.spics_io_num = -1;  // NSS wird von Hand gefuehrt (BUSY-Handshake)
    devcfg.queue_size = 1;
    err = spi_bus_add_device(host, &devcfg, &dev_);
    if (err != ESP_OK) return err;

    err = reset();
    if (err != ESP_OK) return err;

    uint8_t major = 0, minor = 0;
    if (read_firmware_version(major, minor) == ESP_OK) {
        ESP_LOGI(TAG, "PN5180 gefunden, Firmware %u.%u", major, minor);
    }
    ready_ = true;
    return setup_iso15693();
}

bool PN5180::wait_busy(int level, uint32_t timeout_us) {
    int64_t start = esp_timer_get_time();
    while (gpio_get_level(static_cast<gpio_num_t>(pins_.busy)) != level) {
        if (esp_timer_get_time() - start > timeout_us) return false;
        esp_rom_delay_us(20);
    }
    return true;
}

esp_err_t PN5180::transceive(const uint8_t* tx, size_t tx_len, uint8_t* rx, size_t rx_len) {
    const auto nss = static_cast<gpio_num_t>(pins_.nss);
    // 1) BUSY muss LOW sein, 2) NSS LOW, 3) senden, 4) warten bis BUSY HIGH,
    // 5) NSS HIGH, 6) warten bis BUSY LOW (Datenblatt Kap. 11.3)
    if (!wait_busy(0, 50000)) return ESP_ERR_TIMEOUT;
    gpio_set_level(nss, 0);
    esp_rom_delay_us(100);

    spi_transaction_t t = {};
    t.length = tx_len * 8;
    t.tx_buffer = tx;
    esp_err_t err = spi_device_polling_transmit(dev_, &t);
    bool ok = err == ESP_OK && wait_busy(1, 50000);
    gpio_set_level(nss, 1);
    esp_rom_delay_us(50);
    if (!ok) return err != ESP_OK ? err : ESP_ERR_TIMEOUT;
    if (!wait_busy(0, 100000)) return ESP_ERR_TIMEOUT;
    if (rx_len == 0) return ESP_OK;

    // Antwort abholen: 0xFF takten, empfangen
    uint8_t dummy[512];
    if (rx_len > sizeof(dummy)) return ESP_ERR_INVALID_SIZE;
    memset(dummy, 0xFF, rx_len);
    gpio_set_level(nss, 0);
    esp_rom_delay_us(100);
    spi_transaction_t r = {};
    r.length = rx_len * 8;
    r.tx_buffer = dummy;
    r.rx_buffer = rx;
    err = spi_device_polling_transmit(dev_, &r);
    ok = err == ESP_OK && wait_busy(1, 50000);
    gpio_set_level(nss, 1);
    esp_rom_delay_us(50);
    if (!ok) return err != ESP_OK ? err : ESP_ERR_TIMEOUT;
    return wait_busy(0, 100000) ? ESP_OK : ESP_ERR_TIMEOUT;
}

esp_err_t PN5180::write_register(uint8_t reg, uint32_t v) {
    uint8_t buf[6] = {CMD_WRITE_REGISTER, reg, uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24)};
    return transceive(buf, sizeof(buf), nullptr, 0);
}

esp_err_t PN5180::write_register_or(uint8_t reg, uint32_t v) {
    uint8_t buf[6] = {CMD_WRITE_REGISTER_OR_MASK, reg, uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24)};
    return transceive(buf, sizeof(buf), nullptr, 0);
}

esp_err_t PN5180::write_register_and(uint8_t reg, uint32_t v) {
    uint8_t buf[6] = {CMD_WRITE_REGISTER_AND_MASK, reg, uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24)};
    return transceive(buf, sizeof(buf), nullptr, 0);
}

esp_err_t PN5180::read_register(uint8_t reg, uint32_t& value) {
    uint8_t cmd[2] = {CMD_READ_REGISTER, reg};
    uint8_t r[4] = {0};
    esp_err_t err = transceive(cmd, sizeof(cmd), r, sizeof(r));
    value = uint32_t(r[0]) | (uint32_t(r[1]) << 8) | (uint32_t(r[2]) << 16) | (uint32_t(r[3]) << 24);
    return err;
}

esp_err_t PN5180::read_eeprom(uint8_t addr, uint8_t* buf, uint8_t len) {
    uint8_t cmd[3] = {CMD_READ_EEPROM, addr, len};
    return transceive(cmd, sizeof(cmd), buf, len);
}

esp_err_t PN5180::read_firmware_version(uint8_t& major, uint8_t& minor) {
    uint8_t v[2] = {0};
    esp_err_t err = read_eeprom(EEPROM_FIRMWARE_VERSION, v, 2);
    minor = v[0];
    major = v[1];
    if (err == ESP_OK && v[0] == 0xFF && v[1] == 0xFF) return ESP_ERR_NOT_FOUND;  // MISO haengt
    return err;
}

esp_err_t PN5180::irq_status(uint32_t& v) { return read_register(REG_IRQ_STATUS, v); }

esp_err_t PN5180::clear_irq(uint32_t mask) { return write_register(REG_IRQ_CLEAR, mask); }

bool PN5180::wait_irq(uint32_t mask, uint32_t timeout_ms) {
    int64_t deadline = esp_timer_get_time() + int64_t(timeout_ms) * 1000;
    uint32_t v = 0;
    while (esp_timer_get_time() < deadline) {
        if (irq_status(v) == ESP_OK && (v & mask)) return true;
        vTaskDelay(1);
    }
    return false;
}

esp_err_t PN5180::reset() {
    const auto rst = static_cast<gpio_num_t>(pins_.rst);
    gpio_set_level(rst, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(rst, 1);
    vTaskDelay(pdMS_TO_TICKS(10));
    if (!wait_irq(IRQ_IDLE, 100)) {
        ESP_LOGE(TAG, "Kein IDLE nach Reset - Verdrahtung pruefen");
        return ESP_ERR_TIMEOUT;
    }
    return clear_irq(IRQ_ALL);
}

esp_err_t PN5180::load_rf_config(uint8_t tx, uint8_t rx) {
    uint8_t cmd[3] = {CMD_LOAD_RF_CONFIG, tx, rx};
    return transceive(cmd, sizeof(cmd), nullptr, 0);
}

esp_err_t PN5180::setup_iso15693() { return load_rf_config(RF_CFG_ISO15693_TX, RF_CFG_ISO15693_RX); }

esp_err_t PN5180::rf_on() {
    uint8_t cmd[2] = {CMD_RF_ON, 0x00};
    esp_err_t err = transceive(cmd, sizeof(cmd), nullptr, 0);
    if (err != ESP_OK) return err;
    if (!wait_irq(IRQ_RFON, 20)) return ESP_ERR_TIMEOUT;
    return clear_irq(IRQ_RFON);
}

esp_err_t PN5180::rf_off() {
    uint8_t cmd[2] = {CMD_RF_OFF, 0x00};
    esp_err_t err = transceive(cmd, sizeof(cmd), nullptr, 0);
    if (err != ESP_OK) return err;
    wait_irq(IRQ_RFOFF, 20);
    return clear_irq(IRQ_RFOFF);
}

esp_err_t PN5180::send_data(const uint8_t* data, size_t len, uint8_t valid_bits) {
    if (len > 260) return ESP_ERR_INVALID_SIZE;
    // Idle, dann Transceive starten; der Chip muss danach in WAIT_TRANSMIT sein
    esp_err_t err = write_register_and(REG_SYSTEM_CONFIG, 0xFFFFFFF8);
    if (err == ESP_OK) err = write_register_or(REG_SYSTEM_CONFIG, 0x00000003);
    if (err != ESP_OK) return err;
    uint32_t rf_status = 0;
    err = read_register(REG_RF_STATUS, rf_status);
    if (err != ESP_OK) return err;
    if (((rf_status >> 24) & 0x07) != TS_WAIT_TRANSMIT) return ESP_ERR_INVALID_STATE;

    uint8_t buf[262];
    buf[0] = CMD_SEND_DATA;
    buf[1] = valid_bits;
    memcpy(buf + 2, data, len);
    return transceive(buf, len + 2, nullptr, 0);
}

esp_err_t PN5180::read_data(uint8_t* buf, size_t len) {
    if (len > 508) return ESP_ERR_INVALID_SIZE;
    uint8_t cmd[2] = {CMD_READ_DATA, 0x00};
    return transceive(cmd, sizeof(cmd), buf, len);
}

esp_err_t PN5180::inventory(uint8_t uid[8]) {
    if (!ready_) return ESP_ERR_INVALID_STATE;
    // Flags 0x26: hohe Datenrate, Inventory, 1 Slot; Befehl 0x01; Maskenlaenge 0
    static const uint8_t cmd[3] = {0x26, 0x01, 0x00};
    esp_err_t err = clear_irq(IRQ_ALL);
    if (err == ESP_OK) err = send_data(cmd, sizeof(cmd), 0);
    if (err != ESP_OK) return err;

    vTaskDelay(pdMS_TO_TICKS(8));  // Antwortzeit des Tags
    uint32_t irq = 0;
    if (irq_status(irq) != ESP_OK) return ESP_FAIL;
    if (!(irq & IRQ_RX_SOF_DET)) return ESP_ERR_NOT_FOUND;  // kein Tag hat geantwortet
    if (!(irq & IRQ_RX) && !wait_irq(IRQ_RX, 20)) return ESP_ERR_TIMEOUT;

    uint32_t rx_status = 0;
    err = read_register(REG_RX_STATUS, rx_status);
    if (err != ESP_OK) return err;
    size_t len = rx_status & 0x1FF;
    if (len < 10) {
        clear_irq(IRQ_ALL);
        return ESP_ERR_INVALID_RESPONSE;  // z. B. Kollision mehrerer Tags
    }
    uint8_t resp[16] = {0};
    err = read_data(resp, len > sizeof(resp) ? sizeof(resp) : len);
    clear_irq(IRQ_RX_SOF_DET | IRQ_IDLE | IRQ_TX | IRQ_RX);
    if (err != ESP_OK) return err;
    if (resp[0] & 0x01) return ESP_ERR_INVALID_RESPONSE;  // Fehlerflag des Tags
    // Antwort: Flags, DSFID, UID[8] (LSB zuerst)
    memcpy(uid, resp + 2, 8);
    return ESP_OK;
}

void PN5180::power_down() {
    if (ready_) rf_off();
    gpio_set_level(static_cast<gpio_num_t>(pins_.rst), 0);  // Reset = minimaler Strom
    ready_ = false;
}

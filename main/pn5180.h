#pragma once
// Treiber fuer den NFC-Chip NXP PN5180, beschraenkt auf ISO 15693 (ICODE SLIX/SLIX2,
// wie sie auch in Tonies stecken). Liest nur die 8-Byte-UID, schreibt nichts auf Tags.
// Protokoll nach NXP-Datenblatt PN5180 (Host-Interface ueber SPI + BUSY-Leitung).
#include <cstdint>

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_err.h"

class PN5180 {
public:
    struct Pins {
        int sck, mosi, miso, nss, busy, rst;
    };

    esp_err_t begin(const Pins& pins, spi_host_device_t host = SPI2_HOST);
    esp_err_t reset();
    esp_err_t setup_iso15693();     // RF-Konfiguration laden
    esp_err_t rf_on();
    esp_err_t rf_off();

    // ISO-15693-Inventory mit einem Slot. ESP_OK + uid (LSB zuerst) bei Treffer,
    // ESP_ERR_NOT_FOUND wenn kein Tag im Feld, sonst Fehler.
    esp_err_t inventory(uint8_t uid[8]);

    // Firmware-Version aus dem EEPROM (zum Pruefen der Verdrahtung)
    esp_err_t read_firmware_version(uint8_t& major, uint8_t& minor);

    void power_down();  // RF aus, Chip im Reset halten (Tiefschlaf)

private:
    esp_err_t transceive(const uint8_t* tx, size_t tx_len, uint8_t* rx, size_t rx_len);
    esp_err_t write_register(uint8_t reg, uint32_t value);
    esp_err_t write_register_or(uint8_t reg, uint32_t mask);
    esp_err_t write_register_and(uint8_t reg, uint32_t mask);
    esp_err_t read_register(uint8_t reg, uint32_t& value);
    esp_err_t read_eeprom(uint8_t addr, uint8_t* buf, uint8_t len);
    esp_err_t send_data(const uint8_t* data, size_t len, uint8_t valid_bits);
    esp_err_t read_data(uint8_t* buf, size_t len);
    esp_err_t load_rf_config(uint8_t tx, uint8_t rx);
    esp_err_t clear_irq(uint32_t mask);
    esp_err_t irq_status(uint32_t& value);
    bool wait_busy(int level, uint32_t timeout_us);
    bool wait_irq(uint32_t mask, uint32_t timeout_ms);

    spi_device_handle_t dev_ = nullptr;
    Pins pins_{};
    bool ready_ = false;
};

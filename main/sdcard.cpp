#include "sdcard.h"

#include <sys/stat.h>

#include "driver/sdmmc_host.h"
#include "esp_log.h"
#include "esp_vfs_fat.h"
#include "sdkconfig.h"
#include "sdmmc_cmd.h"

namespace sdcard {
namespace {
const char* TAG = "sd";
sdmmc_card_t* s_card = nullptr;
}

esp_err_t mount() {
    esp_vfs_fat_sdmmc_mount_config_t mcfg = {};
    mcfg.format_if_mount_failed = false;  // nie automatisch formatieren: Hoerspiele schuetzen
    mcfg.max_files = 6;
    mcfg.allocation_unit_size = 16 * 1024;

    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    // 20 MHz statt 40: ~10 cm Platine plus ~15 cm ungeschirmtes Kabel; WLAN-Sendepulse fuehrten bei 40 MHz zu
    // CRC-Fehlern im Betrieb. 20 MHz sind immer noch ein Vielfaches dessen, was MP3 braucht.
    host.max_freq_khz = SDMMC_FREQ_DEFAULT;

    sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
    slot.width = 1;
    slot.clk = static_cast<gpio_num_t>(CONFIG_MB_SD_CLK);
    slot.cmd = static_cast<gpio_num_t>(CONFIG_MB_SD_CMD);
    slot.d0 = static_cast<gpio_num_t>(CONFIG_MB_SD_D0);
    slot.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;

    esp_err_t err = esp_vfs_fat_sdmmc_mount(MOUNT, &host, &slot, &mcfg, &s_card);
    if (err != ESP_OK) {
        // Lange oder schlechte Kabel: mit 10 MHz nochmals versuchen
        ESP_LOGW(TAG, "Mount mit 20 MHz fehlgeschlagen (%s), versuche 10 MHz", esp_err_to_name(err));
        host.max_freq_khz = 10000;
        err = esp_vfs_fat_sdmmc_mount(MOUNT, &host, &slot, &mcfg, &s_card);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "SD-Karte nicht lesbar: %s", esp_err_to_name(err));
        s_card = nullptr;
        return err;
    }
    sdmmc_card_print_info(stdout, s_card);
    mkdir(AUDIO_DIR, 0775);
    mkdir(DATA_DIR, 0775);
    return ESP_OK;
}

bool mounted() { return s_card != nullptr; }

void unmount() {
    if (s_card) {
        esp_vfs_fat_sdcard_unmount(MOUNT, s_card);
        s_card = nullptr;
    }
}
}  // namespace sdcard

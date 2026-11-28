// Nachbildung von WLAN, Netzwerk-Interface, Ereignisschleife, mDNS und SD-Karte.
//   MB_SIM_WIFI=off   -> WLAN verbindet nie (Einrichtungs-WLAN testen)
//   MB_SIM_NO_SD=1    -> keine SD-Karte
#include <sys/stat.h>

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_vfs_fat.h"
#include "esp_wifi.h"
#include "mdns.h"
#include "sim.h"

esp_event_base_t WIFI_EVENT = "WIFI_EVENT";
esp_event_base_t IP_EVENT = "IP_EVENT";

namespace {
const char* TAG = "sim";

struct Handler {
    esp_event_base_t base;
    int32_t id;
    esp_event_handler_t fn;
    void* arg;
};
std::mutex s_mutex;
std::vector<Handler> s_handlers;
wifi_mode_t s_mode = WIFI_MODE_STA;
bool s_has_sta_config = false;

struct esp_netif_dummy {
    int kind;
};
esp_netif_dummy s_sta{0}, s_ap{1};

void dispatch(esp_event_base_t base, int32_t id, void* data) {
    std::vector<Handler> copy;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        copy = s_handlers;
    }
    for (const auto& h : copy) {
        if (h.base == base && (h.id == ESP_EVENT_ANY_ID || h.id == id)) h.fn(h.arg, base, id, data);
    }
}

bool wifi_off() {
    const char* v = getenv("MB_SIM_WIFI");
    return v && strcmp(v, "off") == 0;
}

void mkdirs(const std::string& path) {
    std::string cur;
    for (size_t i = 0; i <= path.size(); ++i) {
        if (i == path.size() || path[i] == '/') {
            if (!cur.empty()) mkdir(cur.c_str(), 0775);
        }
        if (i < path.size()) cur.push_back(path[i]);
    }
}
}  // namespace

// ---------------------------------------------------------------- Ereignisse
esp_err_t esp_event_loop_create_default() { return ESP_OK; }

esp_err_t esp_event_handler_instance_register(esp_event_base_t base, int32_t id, esp_event_handler_t fn, void* arg,
                                              esp_event_handler_instance_t*) {
    std::lock_guard<std::mutex> lock(s_mutex);
    s_handlers.push_back({base, id, fn, arg});
    return ESP_OK;
}

// ---------------------------------------------------------------- Netzwerk-Interface
esp_err_t esp_netif_init() { return ESP_OK; }
esp_netif_t* esp_netif_create_default_wifi_sta() { return reinterpret_cast<esp_netif_t*>(&s_sta); }
esp_netif_t* esp_netif_create_default_wifi_ap() { return reinterpret_cast<esp_netif_t*>(&s_ap); }
esp_err_t esp_netif_set_hostname(esp_netif_t*, const char*) { return ESP_OK; }

esp_err_t esp_netif_get_ip_info(esp_netif_t* nif, esp_netif_ip_info_t* info) {
    memset(info, 0, sizeof(*info));
    bool ap = reinterpret_cast<esp_netif_dummy*>(nif) == &s_ap;
    info->ip.addr = ap ? (192u | (168u << 8) | (4u << 16) | (1u << 24)) : (127u | (1u << 24));
    return ESP_OK;
}

// ---------------------------------------------------------------- WLAN
esp_err_t esp_wifi_init(const wifi_init_config_t*) { return ESP_OK; }
esp_err_t esp_wifi_set_storage(wifi_storage_t) { return ESP_OK; }
esp_err_t esp_wifi_set_ps(wifi_ps_type_t) { return ESP_OK; }

esp_err_t esp_wifi_set_mode(wifi_mode_t mode) {
    s_mode = mode;
    if (mode == WIFI_MODE_AP || mode == WIFI_MODE_APSTA) {
        sim_log('I', TAG, "Einrichtungs-WLAN simuliert: Weboberflaeche unter http://localhost:%d", sim::firmware_http_port());
    }
    return ESP_OK;
}

esp_err_t esp_wifi_set_config(wifi_interface_t iface, wifi_config_t*) {
    if (iface == WIFI_IF_STA) s_has_sta_config = true;
    return ESP_OK;
}

esp_err_t esp_wifi_start() {
    if (s_mode == WIFI_MODE_STA || s_mode == WIFI_MODE_APSTA) {
        std::thread([] { dispatch(WIFI_EVENT, WIFI_EVENT_STA_START, nullptr); }).detach();
    }
    return ESP_OK;
}

esp_err_t esp_wifi_connect() {
    std::thread([] {
        std::this_thread::sleep_for(std::chrono::milliseconds(wifi_off() ? 3000 : 300));
        sim::freeze_if_sleeping();
        if (wifi_off() || !s_has_sta_config) {
            wifi_event_sta_disconnected_t ev{};
            ev.reason = 201;  // kein Zugangspunkt gefunden
            dispatch(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, &ev);
            return;
        }
        ip_event_got_ip_t ev{};
        esp_netif_get_ip_info(reinterpret_cast<esp_netif_t*>(&s_sta), &ev.ip_info);
        dispatch(IP_EVENT, IP_EVENT_STA_GOT_IP, &ev);
    }).detach();
    return ESP_OK;
}

esp_err_t esp_wifi_disconnect() { return ESP_OK; }
esp_err_t esp_wifi_stop() { return ESP_OK; }

esp_err_t esp_wifi_sta_get_ap_info(wifi_ap_record_t* rec) {
    rec->rssi = -52;
    return ESP_OK;
}

// ---------------------------------------------------------------- mDNS
esp_err_t mdns_init() { return ESP_OK; }
esp_err_t mdns_hostname_set(const char*) { return ESP_OK; }
esp_err_t mdns_instance_name_set(const char*) { return ESP_OK; }
esp_err_t mdns_service_add(const char* instance, const char* type, const char*, uint16_t, mdns_txt_item_t*, size_t) {
    sim_log('I', TAG, "mDNS-Dienst (simuliert): %s %s", instance ? instance : "", type);
    return ESP_OK;
}

// ---------------------------------------------------------------- TLS
esp_err_t esp_crt_bundle_attach(void*) { return ESP_OK; }  // libcurl prueft mit den Zertifikaten des PCs

// ---------------------------------------------------------------- SD-Karte = Ordner sim_data/sd
struct sdmmc_card_s {
    int dummy;
};

esp_err_t esp_vfs_fat_sdmmc_mount(const char* base, const sdmmc_host_t*, const void*, const esp_vfs_fat_sdmmc_mount_config_t*,
                                  sdmmc_card_t** out) {
    const char* no_sd = getenv("MB_SIM_NO_SD");
    if (no_sd && strcmp(no_sd, "1") == 0) return ESP_ERR_NOT_FOUND;
    mkdirs(base);
    static sdmmc_card_s card;
    *out = &card;
    sim_log('I', TAG, "SD-Karte = Ordner %s", base);
    return ESP_OK;
}

esp_err_t esp_vfs_fat_sdcard_unmount(const char*, sdmmc_card_t*) { return ESP_OK; }
void sdmmc_card_print_info(FILE*, const sdmmc_card_t*) {}

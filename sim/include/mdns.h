#pragma once
#include <cstddef>
#include <cstdint>
#include "esp_err.h"
typedef struct { const char* key; const char* value; } mdns_txt_item_t;
esp_err_t mdns_init(); esp_err_t mdns_hostname_set(const char*); esp_err_t mdns_instance_name_set(const char*);
esp_err_t mdns_service_add(const char*, const char*, const char*, uint16_t, mdns_txt_item_t*, size_t);

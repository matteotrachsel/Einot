#pragma once
#include <cstdint>
#include "esp_err.h"
int64_t esp_timer_get_time();
typedef void* esp_timer_handle_t;
typedef void (*esp_timer_cb_t)(void*);
typedef struct { esp_timer_cb_t callback; void* arg; int dispatch_method; const char* name; bool skip_unhandled_events; } esp_timer_create_args_t;
esp_err_t esp_timer_create(const esp_timer_create_args_t*, esp_timer_handle_t*);
esp_err_t esp_timer_start_once(esp_timer_handle_t, uint64_t);
esp_err_t esp_timer_stop(esp_timer_handle_t);

#pragma once
#include <cstdint>
#include "esp_err.h"
typedef int gpio_num_t;
typedef enum { GPIO_MODE_INPUT=1, GPIO_MODE_OUTPUT=2 } gpio_mode_t;
typedef enum { GPIO_PULLUP_DISABLE=0, GPIO_PULLUP_ENABLE=1 } gpio_pullup_t;
typedef enum { GPIO_PULLDOWN_DISABLE=0 } gpio_pulldown_t;
typedef enum { GPIO_INTR_DISABLE=0 } gpio_int_type_t;
typedef enum { GPIO_DRIVE_CAP_0=0, GPIO_DRIVE_CAP_1=1, GPIO_DRIVE_CAP_2=2, GPIO_DRIVE_CAP_3=3 } gpio_drive_cap_t;
esp_err_t gpio_set_drive_capability(gpio_num_t, gpio_drive_cap_t);
typedef struct { uint64_t pin_bit_mask; gpio_mode_t mode; gpio_pullup_t pull_up_en; gpio_pulldown_t pull_down_en; gpio_int_type_t intr_type; } gpio_config_t;
esp_err_t gpio_config(const gpio_config_t*); esp_err_t gpio_set_level(gpio_num_t, uint32_t); int gpio_get_level(gpio_num_t);
esp_err_t gpio_hold_en(gpio_num_t); esp_err_t gpio_hold_dis(gpio_num_t); void gpio_deep_sleep_hold_en(); esp_err_t gpio_pullup_en(gpio_num_t); esp_err_t gpio_pullup_dis(gpio_num_t);

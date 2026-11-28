#pragma once
#include "driver/gpio.h"
typedef struct { int max_freq_khz; } sdmmc_host_t;
#define SDMMC_HOST_DEFAULT() { .max_freq_khz = 20000 }
#define SDMMC_FREQ_HIGHSPEED 40000
#define SDMMC_FREQ_DEFAULT 20000
typedef struct { gpio_num_t clk, cmd, d0; uint8_t width; uint32_t flags; } sdmmc_slot_config_t;
#define SDMMC_SLOT_CONFIG_DEFAULT() { .clk = 0, .cmd = 0, .d0 = 0, .width = 4, .flags = 0 }
#define SDMMC_SLOT_FLAG_INTERNAL_PULLUP 1

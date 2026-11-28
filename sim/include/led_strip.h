#pragma once
#include <cstdint>
#include "esp_err.h"
typedef void* led_strip_handle_t;
typedef enum { LED_PIXEL_FORMAT_GRB } led_pixel_format_t; typedef enum { LED_MODEL_WS2812 } led_model_t;
typedef struct { int strip_gpio_num; uint32_t max_leds; led_pixel_format_t led_pixel_format; led_model_t led_model; struct { uint32_t invert_out:1; } flags; } led_strip_config_t;
typedef enum { RMT_CLK_SRC_DEFAULT = 4 } rmt_clock_source_t;
typedef struct { rmt_clock_source_t clk_src; uint32_t resolution_hz; size_t mem_block_symbols; struct { uint32_t with_dma:1; } flags; } led_strip_rmt_config_t;
esp_err_t led_strip_new_rmt_device(const led_strip_config_t*, const led_strip_rmt_config_t*, led_strip_handle_t*);
esp_err_t led_strip_set_pixel(led_strip_handle_t, uint32_t, uint32_t, uint32_t, uint32_t);
esp_err_t led_strip_refresh(led_strip_handle_t); esp_err_t led_strip_clear(led_strip_handle_t);

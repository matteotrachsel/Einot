#pragma once
#include <cstddef>
#include <cstdint>
#include "esp_err.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
typedef void* i2s_chan_handle_t;
typedef enum { I2S_NUM_0 } i2s_port_t; typedef enum { I2S_ROLE_MASTER } i2s_role_t;
typedef struct { i2s_port_t id; i2s_role_t role; uint32_t dma_desc_num; uint32_t dma_frame_num; } i2s_chan_config_t;
#define I2S_CHANNEL_DEFAULT_CONFIG(p, r) { .id = p, .role = r, .dma_desc_num = 6, .dma_frame_num = 240 }
typedef struct { uint32_t sample_rate_hz; int clk_src; int mclk_multiple; } i2s_std_clk_config_t;
#define I2S_STD_CLK_DEFAULT_CONFIG(r) { .sample_rate_hz = r, .clk_src = 0, .mclk_multiple = 256 }
typedef enum { I2S_DATA_BIT_WIDTH_16BIT = 16 } i2s_data_bit_width_t; typedef enum { I2S_SLOT_MODE_STEREO = 2 } i2s_slot_mode_t;
typedef struct { i2s_data_bit_width_t data_bit_width; i2s_slot_mode_t slot_mode; } i2s_std_slot_config_t;
#define I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(b, m) { .data_bit_width = b, .slot_mode = m }
#define I2S_GPIO_UNUSED -1
typedef struct { gpio_num_t mclk, bclk, ws, dout, din; } i2s_std_gpio_config_t;
typedef struct { i2s_std_clk_config_t clk_cfg; i2s_std_slot_config_t slot_cfg; i2s_std_gpio_config_t gpio_cfg; } i2s_std_config_t;
esp_err_t i2s_new_channel(const i2s_chan_config_t*, i2s_chan_handle_t*, i2s_chan_handle_t*);
esp_err_t i2s_channel_init_std_mode(i2s_chan_handle_t, const i2s_std_config_t*);
esp_err_t i2s_channel_enable(i2s_chan_handle_t); esp_err_t i2s_channel_disable(i2s_chan_handle_t);
esp_err_t i2s_channel_reconfig_std_clock(i2s_chan_handle_t, const i2s_std_clk_config_t*);
esp_err_t i2s_channel_write(i2s_chan_handle_t, const void*, size_t, size_t*, TickType_t);

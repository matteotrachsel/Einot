idf_component_register(
    SRCS "bt_bridge.c"
    INCLUDE_DIRS "."
    REQUIRES bt nvs_flash esp_driver_i2s esp_driver_uart esp_timer
)

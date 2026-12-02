# cJSON: bis ESP-IDF 5 Kernkomponente "json", ab 6 aus der Registry (espressif/cjson)
if(IDF_VERSION_MAJOR GREATER_EQUAL 6)
    set(MB_JSON cjson)
else()
    set(MB_JSON json)
endif()

idf_component_register(
    SRCS
        "main.cpp"
        "app.cpp"
        "events.cpp"
        "settings.cpp"
        "util.cpp"
        "wifi.cpp"
        "sdcard.cpp"
        "pn5180.cpp"
        "rfid.cpp"
        "audio_output.cpp"
        "mp3_player.cpp"
        "tag_store.cpp"
        "controls.cpp"
        "leds.cpp"
        "power.cpp"
        "http_util.cpp"
        "spotify_auth.cpp"
        "spotify_api.cpp"
        "spotify_control.cpp"
        "web_ui.cpp"
        "bt_link.cpp"
    INCLUDE_DIRS "."
    EMBED_TXTFILES "web/index.html"
    REQUIRES
        driver
        esp_driver_i2s
        esp_driver_spi
        esp_driver_sdmmc
        esp_driver_gpio
        esp_driver_pcnt
        esp_driver_uart
        esp_adc
        esp_wifi
        esp_netif
        esp_event
        esp_http_client
        esp_http_server
        esp-tls
        nvs_flash
        fatfs
        sdmmc
        ${MB_JSON}
        mbedtls
        esp_timer
        spotify_receiver
)

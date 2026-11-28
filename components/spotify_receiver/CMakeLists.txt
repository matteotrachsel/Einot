# Spotify-Connect-Empfaenger: cspot (wenn eingeschaltet und vorhanden) oder Platzhalter.
# Beide Varianten melden dieselben Abhaengigkeiten an, damit die fruehe
# Abhaengigkeitsaufloesung von ESP-IDF (ohne sdkconfig) dasselbe Ergebnis liefert.
set(CSPOT_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../third_party/cspot")
set(MB_USE_CSPOT OFF)
if(CONFIG_MB_SPOTIFY_RECEIVER AND EXISTS "${CSPOT_ROOT}/cspot/CMakeLists.txt")
    set(MB_USE_CSPOT ON)
endif()

if(MB_USE_CSPOT)
    set(MB_RX_SRC "src/receiver_cspot.cpp")
else()
    set(MB_RX_SRC "src/receiver_stub.cpp")
endif()

idf_component_register(
    SRCS ${MB_RX_SRC}
    INCLUDE_DIRS "include"
    PRIV_REQUIRES mbedtls mdns esp_timer nvs_flash
)

if(CMAKE_BUILD_EARLY_EXPANSION)
    return()
endif()

if(MB_USE_CSPOT)
    # Wie in cspot/targets/esp32/main/CMakeLists.txt: Bibliothek als Unterprojekt bauen
    add_subdirectory("${CSPOT_ROOT}/cspot" "${CMAKE_CURRENT_BINARY_DIR}/cspot")
    target_link_libraries(${COMPONENT_LIB} PRIVATE cspot)
elseif(CONFIG_MB_SPOTIFY_RECEIVER)
    message(WARNING "third_party/cspot fehlt - Spotify-Empfaenger wird nicht eingebaut. "
                    "Siehe README, Abschnitt 'cspot einbinden'.")
endif()

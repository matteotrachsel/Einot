# PC-Simulation der Musikbox: baut die unveraenderte Firmware aus ../main gegen
# nachgebildete ESP-IDF-Schnittstellen (sim/include, sim/src).
#
#   cmake -S sim -B build-sim && cmake --build build-sim -j
#   cd build-sim && ./musikbox_sim
#
# Laeuft auf Linux und macOS (Windows: ueber WSL).
cmake_minimum_required(VERSION 3.18)
project(musikbox_sim C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

option(MB_SIM_SPEAKER "Ton ueber die Lautsprecher des PCs (miniaudio)" ON)
option(MB_SIM_SYSTEM_CJSON "cJSON aus dem System statt herunterladen" OFF)

set(FW_DIR ${CMAKE_CURRENT_LIST_DIR}/..)
set(SIM_DIR ${CMAKE_CURRENT_LIST_DIR})

# ---------------------------------------------------------------- Abhaengigkeiten
include(FetchContent)
find_package(Threads REQUIRED)
find_package(CURL REQUIRED)

# SOURCE_SUBDIR zeigt absichtlich ins Leere: nur Quellen laden, nicht deren Build-Systeme ausfuehren
FetchContent_Declare(minimp3
    GIT_REPOSITORY https://github.com/lieff/minimp3.git
    GIT_TAG master
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR _kein_build)
FetchContent_MakeAvailable(minimp3)

if(MB_SIM_SYSTEM_CJSON)
    find_path(CJSON_INCLUDE_DIR cJSON.h PATH_SUFFIXES cjson REQUIRED)
    find_library(CJSON_LIBRARY NAMES cjson libcjson.so.1 REQUIRED)
    add_library(sim_cjson INTERFACE)
    target_include_directories(sim_cjson INTERFACE ${CJSON_INCLUDE_DIR})
    target_link_libraries(sim_cjson INTERFACE ${CJSON_LIBRARY})
else()
    FetchContent_Declare(cjson
        GIT_REPOSITORY https://github.com/DaveGamble/cJSON.git
        GIT_TAG v1.7.18
        GIT_SHALLOW TRUE
        SOURCE_SUBDIR _kein_build)
    FetchContent_MakeAvailable(cjson)
    add_library(sim_cjson STATIC ${cjson_SOURCE_DIR}/cJSON.c)
    target_include_directories(sim_cjson PUBLIC ${cjson_SOURCE_DIR})
endif()

if(MB_SIM_SPEAKER)
    FetchContent_Declare(miniaudio
        GIT_REPOSITORY https://github.com/mackron/miniaudio.git
        GIT_TAG 0.11.21
        GIT_SHALLOW TRUE
        SOURCE_SUBDIR _kein_build)
    FetchContent_MakeAvailable(miniaudio)
endif()

# ---------------------------------------------------------------- Weboberflaeche einbetten
set(MB_INDEX_HTML ${FW_DIR}/main/web/index.html)
configure_file(${SIM_DIR}/src/embed_index.cpp.in ${CMAKE_BINARY_DIR}/embed_index.cpp @ONLY)
set_source_files_properties(${CMAKE_BINARY_DIR}/embed_index.cpp PROPERTIES OBJECT_DEPENDS ${MB_INDEX_HTML})

# ---------------------------------------------------------------- Programm
set(FIRMWARE_SOURCES
    ${FW_DIR}/main/main.cpp
    ${FW_DIR}/main/app.cpp
    ${FW_DIR}/main/events.cpp
    ${FW_DIR}/main/settings.cpp
    ${FW_DIR}/main/util.cpp
    ${FW_DIR}/main/wifi.cpp
    ${FW_DIR}/main/sdcard.cpp
    ${FW_DIR}/main/pn5180.cpp
    ${FW_DIR}/main/rfid.cpp
    ${FW_DIR}/main/audio_output.cpp
    ${FW_DIR}/main/mp3_player.cpp
    ${FW_DIR}/main/tag_store.cpp
    ${FW_DIR}/main/controls.cpp
    ${FW_DIR}/main/leds.cpp
    ${FW_DIR}/main/power.cpp
    ${FW_DIR}/main/http_util.cpp
    ${FW_DIR}/main/spotify_auth.cpp
    ${FW_DIR}/main/spotify_api.cpp
    ${FW_DIR}/main/spotify_control.cpp
    ${FW_DIR}/main/web_ui.cpp
    ${FW_DIR}/main/bt_link.cpp
)

set(SIM_SOURCES
    ${SIM_DIR}/src/sim_main.cpp
    ${SIM_DIR}/src/sim_core.cpp
    ${SIM_DIR}/src/rtos.cpp
    ${SIM_DIR}/src/nvs.cpp
    ${SIM_DIR}/src/hardware.cpp
    ${SIM_DIR}/src/audio.cpp
    ${SIM_DIR}/src/net_storage.cpp
    ${SIM_DIR}/src/http_client.cpp
    ${SIM_DIR}/src/http_server.cpp
    ${SIM_DIR}/src/receiver_sim.cpp
    ${SIM_DIR}/src/bt_module.cpp
    ${SIM_DIR}/src/mp3_minimp3.cpp
    ${SIM_DIR}/src/sha256.cpp
    ${SIM_DIR}/src/panel_console.cpp
    ${CMAKE_BINARY_DIR}/embed_index.cpp
)
if(MB_SIM_SPEAKER)
    list(APPEND SIM_SOURCES ${SIM_DIR}/src/miniaudio_impl.c)
endif()

add_executable(musikbox_sim ${FIRMWARE_SOURCES} ${SIM_SOURCES})

# Nachbildungen zuerst, damit sie die ESP-IDF-Header ersetzen
target_include_directories(musikbox_sim PRIVATE
    ${SIM_DIR}/include
    ${SIM_DIR}/src
    ${FW_DIR}/main
    ${FW_DIR}/components/spotify_receiver/include
    ${minimp3_SOURCE_DIR}
)
target_compile_options(musikbox_sim PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-include ${SIM_DIR}/include/sim_overrides.h>
    -Wall -Wno-unused-parameter -Wno-missing-field-initializers)

target_link_libraries(musikbox_sim PRIVATE sim_cjson CURL::libcurl Threads::Threads ${CMAKE_DL_LIBS})
if(NOT APPLE)
    target_link_libraries(musikbox_sim PRIVATE m)
endif()

if(MB_SIM_SPEAKER)
    target_compile_definitions(musikbox_sim PRIVATE MB_SIM_HAVE_MINIAUDIO=1)
    target_include_directories(musikbox_sim PRIVATE ${miniaudio_SOURCE_DIR})
    if(APPLE)
        target_link_libraries(musikbox_sim PRIVATE "-framework CoreFoundation" "-framework CoreAudio" "-framework AudioToolbox")
    endif()
endif()

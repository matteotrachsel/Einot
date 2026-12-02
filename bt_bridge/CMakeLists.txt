# Bluetooth-Koprozessor der Musikbox (klassischer ESP32, z. B. ESP32-DevKitC V4 mit WROOM-32E)
#   idf.py set-target esp32 && idf.py build flash
cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(bt_bridge)

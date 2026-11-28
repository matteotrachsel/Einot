#pragma once
#include "esp_err.h"

// Einhaengepunkt der SD-Karte; die PC-Simulation setzt hier einen lokalen Ordner
#ifndef MB_SD_ROOT
#define MB_SD_ROOT "/sdcard"
#endif

namespace sdcard {
constexpr const char* MOUNT = MB_SD_ROOT;
constexpr const char* AUDIO_DIR = MB_SD_ROOT "/audio";      // Hoerspiele: ein Ordner pro Figur
constexpr const char* DATA_DIR = MB_SD_ROOT "/musikbox";    // Zuordnungen, Fortsetzungspunkte
esp_err_t mount();
bool mounted();
void unmount();
}  // namespace sdcard

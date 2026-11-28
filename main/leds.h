#pragma once
// LED-Ring: Grundzustand plus kurze Einblendungen (Lautstaerke, Akku, Hinweise)
#include "esp_err.h"

namespace leds {
enum class Mode { Off, Boot, Setup, Idle, PlayingLocal, PlayingSpotify, Paused, Busy };
enum class Flash { TagUnknown, Error, Ok, BatteryLow };

esp_err_t init();
void set_mode(Mode m);
void flash(Flash f);
void show_level(int value, int max);       // z. B. Lautstaerke, 1,5 s eingeblendet
void show_battery(int percent);
void off();                                // sofort aus (vor dem Tiefschlaf)
}  // namespace leds

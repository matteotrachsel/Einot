#pragma once
// Tasten (aktiv LOW, interne Pull-ups), Drehgeber (Hardware-Zaehler PCNT) und
// Kopfhoerer-Erkennung. Meldet alles als Ereignis an die App.
#include "esp_err.h"

namespace controls {
esp_err_t init();
bool headphone_plugged();
bool play_button_pressed();
}  // namespace controls

#pragma once
// Tasten (aktiv LOW, interne Pull-ups) und Drehgeber (Hardware-Zaehler PCNT).
// Meldet alles als Ereignis an die App. Kopfhoerer laufen ueber Bluetooth (bt_link.h).
#include "esp_err.h"

namespace controls {
esp_err_t init();
bool play_button_pressed();
}  // namespace controls

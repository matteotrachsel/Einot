#pragma once
// Akkuueberwachung und Tiefschlaf.
//
// Schlafstrategie: Die Box wacht alle CONFIG_MB_STANDBY_POLL_MS kurz auf und schaut
// nach einer Figur (main.cpp, "Schnellpruefung"). Nach CONFIG_MB_STANDBY_POLL_HOURS
// ohne Figur weckt nur noch die Play-Taste, damit der Akku nicht leerlaeuft.
#include <cstdint>

#include "esp_err.h"

namespace power {
enum class WakeReason { PowerOn, Button, TagPoll, Other };

WakeReason wake_reason();
esp_err_t init_battery();
int battery_mv();          // -1 wenn kein Messpin
int battery_percent();     // -1 wenn kein Messpin
bool battery_critical();

// Schlafzaehler (RTC-Speicher, ueberlebt den Tiefschlaf)
void reset_standby_counter();
bool standby_polling_allowed();

// Tag, das beim Einschlafen auflag: weckt die Box nicht erneut, bis es entfernt wurde
void set_ignored_uid(const char* uid);
const char* ignored_uid();
void clear_ignored_uid();

// Lautstaerke ueber den Tiefschlaf retten (-1 = keine gespeichert)
void save_volume(int level);
int saved_volume();

// 5-V-Schiene der Traegerplatine (PN5180-Sender, LED-Ring, Bluetooth-Modul).
// on=true wartet kurz, bis Wandler und Verbraucher stabil laufen.
void rail_5v(bool on);

// Box schlafen legen. poll_tags=false: nur die Taste weckt.
[[noreturn]] void deep_sleep(bool poll_tags);
}  // namespace power

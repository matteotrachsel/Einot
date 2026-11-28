#pragma once
// Zentrale Steuerlogik: verarbeitet alle Ereignisse in einem Task und entscheidet,
// was gespielt wird (SD-Karte, Stream oder Spotify).
#include <string>

namespace app {
struct Status {
    std::string active;       // "none" | "local" | "spotify"
    bool paused = false;
    std::string active_uid;
    std::string last_uid;     // zuletzt gelesener Tag (fuer die Zuordnung im Web)
    int sleep_timer_min = 0;  // verbleibende Minuten, 0 = aus
};

[[noreturn]] void run();
Status status();
void touch();                 // Aktivitaet (z. B. Weboberflaeche): verzoegert den Schlaf
}  // namespace app

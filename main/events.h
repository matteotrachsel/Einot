#pragma once
// Zentrale Ereigniswarteschlange: Treiber und Web-Oberflaeche melden Ereignisse,
// die App-Logik (app.cpp) verarbeitet sie nacheinander in einem einzigen Task.
#include <cstdint>
#include <cstddef>

enum class EvType : uint8_t {
    TagPlaced,        // uid = gelesene Tag-ID
    TagRemoved,       // uid = entfernte Tag-ID
    BtnPlayPause,
    BtnPlayLong,      // langer Druck: Stopp
    BtnNext,
    BtnPrev,
    VolumeDelta,      // value = +n / -n Rastungen
    HeadphoneChanged, // Bluetooth-Kopfhoerer: value = 1 verbunden, 0 getrennt
    JackChanged,      // Kopfhoererbuchse 3,5 mm: value = 1 eingesteckt, 0 herausgezogen
    PlayerFinished,   // lokale Wiedergabeliste zu Ende
    PlayerError,      // lokale Wiedergabe fehlgeschlagen
    SpotifyPlaying,   // Spotify-Empfaenger spielt (value 1) / pausiert (0)
    SpotifyError,     // Steuerung per Web-API fehlgeschlagen, value = Fehlercode
    WebCommand,       // value = WebCmd, uid optional
};

enum class WebCmd : int32_t { PlayPause = 0, Stop, Next, Prev, PlayTag, VolumeSet };

struct Event {
    EvType type;
    int32_t value = 0;
    char uid[24] = {0};
};

namespace events {
bool init();
bool post(const Event& ev);
bool post(EvType type, int32_t value = 0, const char* uid = nullptr);
bool receive(Event& ev, uint32_t timeout_ms);
}  // namespace events

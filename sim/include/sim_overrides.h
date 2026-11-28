#pragma once
// Wird beim Bauen der Simulation in jede Firmware-Datei eingebunden (-include).
// Lenkt Pfade und Spotify-Adressen um; auf dem ESP32 gelten die Standardwerte.

// Virtuelle SD-Karte: Ordner sim_data/sd im aktuellen Verzeichnis
#define MB_SD_ROOT "sim_data/sd"

#ifdef __cplusplus
extern "C" {
#endif
const char* sim_spotify_api_base(void);       // MB_SIM_SPOTIFY_API, Standard https://api.spotify.com/v1
const char* sim_spotify_accounts_base(void);  // MB_SIM_SPOTIFY_ACCOUNTS, Standard https://accounts.spotify.com
#ifdef __cplusplus
}
#endif
#define MB_SPOTIFY_API_BASE sim_spotify_api_base()
#define MB_SPOTIFY_ACCOUNTS_BASE sim_spotify_accounts_base()

// Einstiegspunkt der PC-Simulation: startet Panel und Konsole, dann die echte Firmware (app_main)
#include <signal.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "esp_log.h"
#include "sim.h"

extern "C" void app_main(void);

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IOLBF, 0);
    signal(SIGPIPE, SIG_IGN);  // Browser bricht Verbindung ab: nicht die Simulation beenden
    sim::set_argv(argc, argv);
    mkdir(sim::data_dir().c_str(), 0775);

    sim::Wake wake = sim::Wake::None;
    bool from_restart = false;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--wake=timer") == 0) wake = sim::Wake::Timer, from_restart = true;
        else if (strcmp(argv[i], "--wake=button") == 0) wake = sim::Wake::Button, from_restart = true;
        else if (strcmp(argv[i], "--wake=none") == 0) from_restart = true;
        else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printf("Musikbox-Simulator\n\n"
                   "  ./musikbox_sim            Start (wie Strom einschalten)\n\n"
                   "Umgebungsvariablen:\n"
                   "  MB_SIM_AUDIO=miniaudio|wav|null   Audioausgabe (Standard: Lautsprecher)\n"
                   "  MB_SIM_HTTP_PORT=8080             Weboberflaeche der Box\n"
                   "  MB_SIM_PANEL_PORT=8081            Bedienpanel\n"
                   "  MB_SIM_LISTEN_ALL=1               auch aus dem Heimnetz erreichbar (z. B. Handy)\n"
                   "  MB_SIM_WIFI=off                   WLAN verbindet nie\n"
                   "  MB_SIM_NO_SD=1                    keine SD-Karte\n"
                   "  MB_SIM_FAST_STANDBY=1             im Schlaf nur alle 5 s statt 1,5 s aufwachen\n"
                   "  MB_SIM_SPOTIFY_API, MB_SIM_SPOTIFY_ACCOUNTS   Spotify-Adressen (fuer Testserver)\n");
            return 0;
        }
    }
    sim::set_wake_cause(wake);
    if (from_restart) {
        sim::restore_rtc_memory();  // RTC-Speicher ueberlebt Tiefschlaf und Neustart
    } else {
        unlink(sim::data_path("rtc.bin").c_str());  // Strom ein: RTC-Speicher leer
    }
    sim::load_state();
    sim::start_panel();
    sim::start_console();
    if (!from_restart) {
        printf("\nBedienpanel:      http://localhost:%d\nWeboberflaeche:   http://localhost:%d\n"
               "Konsole: '?' + Enter fuer Befehle\n\n",
               sim::panel_http_port(), sim::firmware_http_port());
    }
    app_main();  // kehrt nicht zurueck (app::run)
    return 0;
}

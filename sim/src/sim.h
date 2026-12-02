#pragma once
// Interne Schnittstelle der PC-Simulation: der Zustand der "virtuellen Hardware".
// Die Firmware sieht davon nichts; sie spricht nur mit den nachgebildeten ESP-IDF-APIs.
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

namespace sim {

struct Figure {
    std::string uid;    // 16 Hex-Zeichen, z. B. E004015000000001
    std::string label;  // Anzeige im Panel
};

// Virtuelle Bluetooth-Kopfhoerer (ein-/ausschaltbar im Panel)
struct Headset {
    std::string mac, name;
    bool on = true;
};

struct Rgb {
    uint8_t r = 0, g = 0, b = 0;
};

// Gemeinsamer Zustand, geschuetzt durch mutex()
struct State {
    std::vector<Figure> figures;
    std::string tag_on_reader;     // UID der aufgelegten Figur oder ""
    std::vector<Headset> headsets;
    bool bt_powered = false;       // EN des Bluetooth-Moduls
    std::string bt_state = "aus";  // Anzeige im Panel
    std::string bt_connected;      // MAC der verbundenen Kopfhoerer
    int battery_mv = 3300;         // Akkuspannung (LiFePO4: 2800..3400)
    bool btn_play = false, btn_next = false, btn_prev = false;  // true = gedrueckt
    int encoder_count = 0;
    std::vector<Rgb> leds;
    bool sleeping = false;
    std::string audio_backend;
    double audio_seconds = 0;      // bisher ausgegebene Audiodauer
    uint32_t audio_rate = 0;
    bool audio_active = false;
    bool amp_on = false;           // Verstaerker eingeschaltet (Lautsprecher)
    bool jack = false;             // Stecker in der Kopfhoererbuchse 3,5 mm
    int audio_peak = 0;            // Spitzenpegel der letzten ca. 0,2 s (0..32767)
    bool browser_audio = false;    // Panel holt den Ton gerade ab
    std::deque<std::string> log;   // letzte Logzeilen fuer das Panel
};

std::mutex& mutex();
State& state();

// Persistenz des Panel-Zustands (Figuren, aufgelegter Tag, Akku, Kopfhoerer an/aus)
void save_state();
void load_state();

// Datenordner ./sim_data im aktuellen Verzeichnis, darin sd/ (virtuelle SD-Karte) und Zustandsdateien
const std::string& data_dir();
std::string data_path(const std::string& name);

// Konfiguration aus Umgebungsvariablen
int firmware_http_port();   // MB_SIM_HTTP_PORT, Standard 8080
int panel_http_port();      // MB_SIM_PANEL_PORT, Standard 8081
bool fast_standby();        // MB_SIM_FAST_STANDBY=1: Timer-Aufwachen nur alle 5 s statt 1,5 s

// Tasten: kurz druecken (ms) im Hintergrund
void press_button(const std::string& which, int hold_ms);
void place_figure(const std::string& uid);
void remove_figure();
void turn_encoder(int detents);

// Bluetooth-Modul (bt_module.cpp): EN-Pin, Kopfhoerer ein/aus, Taste am Kopfhoerer
void bt_set_power(bool on);
void bt_headset_power(const std::string& mac, bool on);
bool bt_headset_key(const std::string& key);   // false: keine Kopfhoerer verbunden

// Tiefschlaf / Neustart
enum class Wake { None, Button, Timer };
Wake wake_cause();
void set_wake_cause(Wake w);
void configure_ext1_wakeup(bool enabled);
void configure_timer_wakeup(uint64_t us);
[[noreturn]] void enter_deep_sleep();
[[noreturn]] void restart_process(Wake cause);
void restore_rtc_memory();
void freeze_if_sleeping();      // von den RTOS-Nachbildungen aufgerufen: haelt Tasks im Schlaf an

// Ton fuer den Browser: PCM seit Position pos (Stereo-Samples). Liefert hoechstens 1 s.
// epoch wechselt bei neuer Abtastrate oder Neustart; dann beginnt der Client neu.
struct PcmChunk {
    std::string data;   // s16le, verschraenkt
    uint64_t next_pos = 0;
    uint32_t rate = 44100;
    uint32_t epoch = 0;
};
PcmChunk pcm_since(uint64_t pos, uint32_t epoch);

// Testton (1,5 s) ueber denselben Ausgang wie die Firmware, um den Ton am PC zu pruefen.
// false, wenn die Firmware gerade spielt oder schon ein Testton laeuft.
bool play_test_tone();

// Start der Simulationsdienste
void start_panel();
void start_console();
void set_argv(int argc, char** argv);

// HTTP-Server (gemeinsam fuer Firmware-httpd und Panel)
struct HttpRequest {
    std::string method, path, query, body;
};
struct HttpResponse {
    std::string status = "200 OK";
    std::string type = "text/plain";
    std::vector<std::pair<std::string, std::string>> headers;
    std::string body;
};
using HttpHandler = HttpResponse (*)(const HttpRequest&);
bool start_http_server(int port, void (*dispatch)(const HttpRequest&, HttpResponse&), const char* name);

}  // namespace sim

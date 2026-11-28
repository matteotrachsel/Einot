// Bedienpanel (Browser, Port 8081) und Konsolenbefehle der Simulation
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <string>
#include <thread>

#include "esp_log.h"
#include "panel_html.h"
#include "sim.h"

namespace sim {
namespace {
std::string json_escape(const std::string& s) {
    std::string out;
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
        }
    }
    return out;
}

std::string param(const std::string& query, const std::string& key) {
    size_t pos = 0;
    while (pos <= query.size()) {
        size_t amp = query.find('&', pos);
        if (amp == std::string::npos) amp = query.size();
        std::string pair = query.substr(pos, amp - pos);
        size_t eq = pair.find('=');
        if (pair.substr(0, eq) == key) {
            std::string v = eq == std::string::npos ? "" : pair.substr(eq + 1);
            std::string out;
            for (size_t i = 0; i < v.size(); ++i) {
                if (v[i] == '%' && i + 2 < v.size()) {
                    out.push_back(static_cast<char>(std::stoi(v.substr(i + 1, 2), nullptr, 16)));
                    i += 2;
                } else {
                    out.push_back(v[i] == '+' ? ' ' : v[i]);
                }
            }
            return out;
        }
        pos = amp + 1;
    }
    return "";
}

std::string state_json() {
    std::lock_guard<std::mutex> lock(mutex());
    const State& s = state();
    std::ostringstream o;
    o << "{\"leds\":[";
    for (size_t i = 0; i < s.leds.size(); ++i) {
        char hex[10];
        snprintf(hex, sizeof(hex), "\"#%02x%02x%02x\"", s.leds[i].r, s.leds[i].g, s.leds[i].b);
        o << (i ? "," : "") << hex;
    }
    o << "],\"tag\":\"" << json_escape(s.tag_on_reader) << "\",\"figures\":[";
    for (size_t i = 0; i < s.figures.size(); ++i) {
        o << (i ? "," : "") << "{\"uid\":\"" << s.figures[i].uid << "\",\"label\":\"" << json_escape(s.figures[i].label) << "\"}";
    }
    o << "],\"sleeping\":" << (s.sleeping ? "true" : "false") << ",\"headphone\":" << (s.headphone ? "true" : "false")
      << ",\"battery_mv\":" << s.battery_mv << ",\"amp\":" << (s.amp_on ? "true" : "false") << ",\"audio\":\""
      << json_escape(s.audio_backend) << "\",\"audio_active\":" << (s.audio_active ? "true" : "false")
      << ",\"audio_peak\":" << s.audio_peak << ",\"browser_audio\":" << (s.browser_audio ? "true" : "false")
      << ",\"fw_port\":" << firmware_http_port() << ",\"log\":[";
    size_t start = s.log.size() > 60 ? s.log.size() - 60 : 0;
    for (size_t i = start; i < s.log.size(); ++i) o << (i > start ? "," : "") << "\"" << json_escape(s.log[i]) << "\"";
    o << "]}";
    return o.str();
}

// Gemeinsame Aktionen fuer Panel und Konsole
bool do_action(const std::string& what, const std::string& query) {
    if (what == "place") {
        std::string uid = param(query, "uid");
        if (uid.size() != 16) return false;
        place_figure(uid);
    } else if (what == "remove") {
        remove_figure();
    } else if (what == "press") {
        int ms = atoi(param(query, "ms").c_str());
        press_button(param(query, "btn"), ms > 0 ? ms : 150);
    } else if (what == "enc") {
        turn_encoder(atoi(param(query, "d").c_str()));
    } else if (what == "headphone") {
        {
            std::lock_guard<std::mutex> lock(mutex());
            state().headphone = param(query, "on") == "1";
        }
        save_state();
    } else if (what == "battery") {
        {
            std::lock_guard<std::mutex> lock(mutex());
            state().battery_mv = atoi(param(query, "mv").c_str());
        }
        save_state();
    } else {
        return false;
    }
    return true;
}

void panel_dispatch(const HttpRequest& req, HttpResponse& resp) {
    if (req.path == "/") {
        resp.type = "text/html; charset=utf-8";
        resp.body = PANEL_HTML;
    } else if (req.path == "/state") {
        resp.type = "application/json";
        resp.headers.emplace_back("Cache-Control", "no-store");
        resp.body = state_json();
    } else if (req.path == "/pcm") {
        uint64_t pos = strtoull(param(req.query, "pos").c_str(), nullptr, 10);
        uint32_t epoch = static_cast<uint32_t>(strtoul(param(req.query, "epoch").c_str(), nullptr, 10));
        PcmChunk c = pcm_since(pos, epoch);
        resp.type = "application/octet-stream";
        resp.headers.emplace_back("Cache-Control", "no-store");
        resp.headers.emplace_back("X-Pos", std::to_string(c.next_pos));
        resp.headers.emplace_back("X-Rate", std::to_string(c.rate));
        resp.headers.emplace_back("X-Epoch", std::to_string(c.epoch));
        resp.body = std::move(c.data);
    } else if (req.path == "/action" && req.method == "POST") {
        bool ok = do_action(param(req.query, "do"), req.query);
        resp.type = "application/json";
        resp.body = ok ? "{\"ok\":true}" : "{\"ok\":false}";
        if (!ok) resp.status = "400 Bad Request";
    } else {
        resp.status = "404 Not Found";
        resp.body = "not found";
    }
}

const char* HELP =
    "Befehle: 1..9 Figur auflegen | r Figur weg | p Play kurz | P Play lang | n Vor | b Zurueck |\n"
    "         + / - Lautstaerke | h Kopfhoerer an/aus | bat <mV> | wait <ms> | q Ende | ? Hilfe";

void console_command(const std::string& raw) {
    std::string line = raw;
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
    if (line.empty()) return;
    std::istringstream in(line);
    std::string cmd;
    in >> cmd;
    if (cmd.size() == 1 && cmd[0] >= '1' && cmd[0] <= '9') {
        size_t idx = static_cast<size_t>(cmd[0] - '1');
        std::string uid;
        {
            std::lock_guard<std::mutex> lock(mutex());
            if (idx < state().figures.size()) uid = state().figures[idx].uid;
        }
        if (!uid.empty()) place_figure(uid);
    } else if (cmd == "r") {
        remove_figure();
    } else if (cmd == "p") {
        press_button("play", 150);
    } else if (cmd == "P") {
        press_button("play", 1800);
    } else if (cmd == "n") {
        press_button("next", 150);
    } else if (cmd == "b") {
        press_button("prev", 150);
    } else if (cmd == "+" || cmd == "-") {
        turn_encoder(cmd == "+" ? 1 : -1);
    } else if (cmd == "h") {
        {
            std::lock_guard<std::mutex> lock(mutex());
            state().headphone = !state().headphone;
        }
        save_state();
    } else if (cmd == "bat") {
        int mv = 0;
        in >> mv;
        do_action("battery", "mv=" + std::to_string(mv));
    } else if (cmd == "wait") {
        int ms = 0;
        in >> ms;
        std::this_thread::sleep_for(std::chrono::milliseconds(ms));
    } else if (cmd == "q") {
        save_state();
        printf("Simulation beendet\n");
        fflush(stdout);
        _exit(0);
    } else {
        printf("%s\n", HELP);
        fflush(stdout);
    }
}
}  // namespace

void start_panel() {
    if (start_http_server(panel_http_port(), panel_dispatch, "Bedienpanel")) {
        sim_log('I', "sim", "Bedienpanel: http://localhost:%d  |  Weboberflaeche der Box: http://localhost:%d",
                panel_http_port(), firmware_http_port());
    }
}

void start_console() {
    // Zeichenweise lesen (ohne Puffer), damit beim simulierten Neustart nichts verloren geht
    std::thread([] {
        std::string line;
        char c;
        while (::read(0, &c, 1) == 1) {
            if (c == '\n') {
                console_command(line);
                line.clear();
            } else {
                line.push_back(c);
            }
        }
    }).detach();
}
}  // namespace sim

#include "web_ui.h"

#include <dirent.h>

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

#include "app.h"
#include "audio_output.h"
#include "bt_link.h"
#include "cJSON.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_system.h"
#include "events.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mp3_player.h"
#include "power.h"
#include "sdcard.h"
#include "settings.h"
#include "spotify_auth.h"
#include "spotify_control.h"
#include "spotify_receiver.h"
#include "tag_store.h"
#include "util.h"
#include "wifi.h"

extern const char index_html_start[] asm("_binary_index_html_start");
extern const char index_html_end[] asm("_binary_index_html_end");

namespace web_ui {
namespace {
const char* TAG = "web";
constexpr size_t MAX_BODY = 4096;

// ---------------------------------------------------------------- Hilfen
bool read_body(httpd_req_t* req, std::string& out) {
    if (req->content_len > MAX_BODY) return false;
    out.resize(req->content_len);
    size_t got = 0;
    while (got < req->content_len) {
        int r = httpd_req_recv(req, out.data() + got, req->content_len - got);
        if (r == HTTPD_SOCK_ERR_TIMEOUT) continue;
        if (r <= 0) return false;
        got += r;
    }
    return true;
}

cJSON* read_json(httpd_req_t* req) {
    std::string body;
    if (!read_body(req, body)) return nullptr;
    return cJSON_Parse(body.c_str());
}

esp_err_t send_json(httpd_req_t* req, cJSON* root, const char* status = "200 OK") {
    char* txt = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    esp_err_t err = httpd_resp_sendstr(req, txt ? txt : "{}");
    cJSON_free(txt);
    return err;
}

esp_err_t send_result(httpd_req_t* req, bool ok, const std::string& error = "") {
    cJSON* r = cJSON_CreateObject();
    cJSON_AddBoolToObject(r, "ok", ok);
    if (!error.empty()) cJSON_AddStringToObject(r, "error", error.c_str());
    return send_json(req, r, ok ? "200 OK" : "400 Bad Request");
}

std::string jstr(const cJSON* o, const char* key) {
    const cJSON* v = cJSON_GetObjectItemCaseSensitive(o, key);
    return cJSON_IsString(v) && v->valuestring ? v->valuestring : "";
}

int jint(const cJSON* o, const char* key, int def) {
    const cJSON* v = cJSON_GetObjectItemCaseSensitive(o, key);
    return cJSON_IsNumber(v) ? v->valueint : def;
}

std::string query(httpd_req_t* req, const char* key) {
    char buf[128];
    size_t len = httpd_req_get_url_query_len(req) + 1;
    if (len <= 1) return "";
    std::string q(len, '\0');
    if (httpd_req_get_url_query_str(req, q.data(), len) != ESP_OK) return "";
    if (httpd_query_key_value(q.c_str(), key, buf, sizeof(buf)) != ESP_OK) return "";
    return util::url_decode(buf);
}

void restart_later() {
    xTaskCreate([](void*) {
        vTaskDelay(pdMS_TO_TICKS(1500));
        tags::flush_resume();
        esp_restart();
    }, "restart", 2048, nullptr, 1, nullptr);
}

// ---------------------------------------------------------------- Seiten
esp_err_t h_index(httpd_req_t* req) {
    app::touch();
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    // EMBED_TXTFILES haengt ein abschliessendes Nullbyte an, das nicht mitgeschickt wird
    return httpd_resp_send(req, index_html_start, index_html_end - index_html_start - 1);
}

esp_err_t h_status(httpd_req_t* req) {
    app::touch();
    Settings cfg = settings::get();
    app::Status a = app::status();
    player::Status p = player::status();
    spotify_ctl::Status sp = spotify_ctl::status();

    cJSON* r = cJSON_CreateObject();
    cJSON_AddStringToObject(r, "device", cfg.device_name.c_str());
    cJSON_AddStringToObject(r, "ip", wifi::ip().c_str());
    cJSON_AddBoolToObject(r, "wifi", wifi::connected());
    cJSON_AddNumberToObject(r, "rssi", wifi::rssi());
    cJSON_AddBoolToObject(r, "setup_ap", wifi::setup_ap_active());
    cJSON_AddNumberToObject(r, "battery", power::battery_percent());
    cJSON_AddNumberToObject(r, "battery_mv", power::battery_mv());
    cJSON_AddNumberToObject(r, "volume", audio_out::volume());
    cJSON_AddNumberToObject(r, "volume_max", audio_out::max_volume());
    cJSON_AddBoolToObject(r, "headphone", audio_out::headphone());
    cJSON_AddBoolToObject(r, "headphone_bt", audio_out::headphone_bluetooth());
    cJSON_AddBoolToObject(r, "headphone_jack", audio_out::headphone_jack());
    {
        bt_link::Status bs = bt_link::status();
        cJSON* b = cJSON_AddObjectToObject(r, "bt");
        cJSON_AddStringToObject(b, "state", bt_link::state_name(bs.state));
        cJSON_AddStringToObject(b, "paired_mac", bs.paired_mac.c_str());
        cJSON_AddStringToObject(b, "paired_name", bs.paired_name.c_str());
        cJSON_AddBoolToObject(b, "scanning", bs.scanning);
        cJSON_AddStringToObject(b, "error", bs.error.c_str());
    }
    cJSON_AddBoolToObject(r, "sd", sdcard::mounted());
    cJSON_AddStringToObject(r, "active", a.active.c_str());
    cJSON_AddBoolToObject(r, "paused", a.paused);
    cJSON_AddStringToObject(r, "active_uid", a.active_uid.c_str());
    cJSON_AddStringToObject(r, "last_uid", a.last_uid.c_str());
    cJSON_AddNumberToObject(r, "sleep_timer_min", a.sleep_timer_min);
    if (a.active == "local") {
        cJSON_AddStringToObject(r, "title", p.title.c_str());
        cJSON_AddNumberToObject(r, "track", p.track + 1);
        cJSON_AddNumberToObject(r, "track_count", p.track_count);
    }
    cJSON* s = cJSON_AddObjectToObject(r, "spotify");
    cJSON_AddBoolToObject(s, "receiver_compiled", sp.receiver_compiled_in);
    cJSON_AddStringToObject(s, "receiver", sp.receiver_state.c_str());
    cJSON_AddBoolToObject(s, "linked", sp.linked);
    cJSON_AddBoolToObject(s, "client_id_set", !cfg.spotify_client_id.empty());
    cJSON_AddBoolToObject(s, "playing", sp.playing);
    cJSON_AddStringToObject(s, "error", sp.last_error.c_str());
    cJSON_AddStringToObject(s, "redirect_uri", spotify_auth::REDIRECT_URI);
    return send_json(req, r);
}

// ---------------------------------------------------------------- Tags
esp_err_t h_tags_get(httpd_req_t* req) {
    cJSON* r = cJSON_CreateObject();
    cJSON* arr = cJSON_AddArrayToObject(r, "tags");
    std::vector<TagEntry> all = tags::all();
    std::sort(all.begin(), all.end(), [](const TagEntry& a, const TagEntry& b) { return util::natural_less(a.name, b.name); });
    for (const auto& e : all) {
        cJSON* o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "uid", e.uid.c_str());
        cJSON_AddStringToObject(o, "name", e.name.c_str());
        cJSON_AddStringToObject(o, "type", tags::type_name(e.type));
        cJSON_AddStringToObject(o, "target", e.target.c_str());
        cJSON_AddStringToObject(o, "mode", tags::mode_name(e.mode));
        ResumeInfo ri;
        cJSON_AddBoolToObject(o, "has_resume", tags::get_resume(e.uid, ri));
        cJSON_AddItemToArray(arr, o);
    }
    return send_json(req, r);
}

esp_err_t h_tags_post(httpd_req_t* req) {
    app::touch();
    if (!sdcard::mounted()) return send_result(req, false, "Keine SD-Karte - Zuordnungen werden dort gespeichert");
    cJSON* j = read_json(req);
    if (!j) return send_result(req, false, "Ungueltige Anfrage");
    TagEntry e;
    e.uid = jstr(j, "uid");
    e.name = jstr(j, "name");
    e.target = jstr(j, "target");
    bool ok_type = tags::parse_type(jstr(j, "type"), e.type);
    bool ok_mode = tags::parse_mode(jstr(j, "mode"), e.mode);
    cJSON_Delete(j);
    std::string error;
    if (!ok_type || !ok_mode) return send_result(req, false, "Typ oder Modus unbekannt");
    if (!tags::validate(e, error)) return send_result(req, false, error);
    if (tags::put(e) != ESP_OK) return send_result(req, false, "Speichern auf SD fehlgeschlagen");
    return send_result(req, true);
}

esp_err_t h_tags_delete(httpd_req_t* req) {
    std::string uid = query(req, "uid");
    esp_err_t err = tags::remove(uid);
    return send_result(req, err == ESP_OK, err == ESP_OK ? "" : "Tag nicht gefunden");
}

esp_err_t h_folders(httpd_req_t* req) {
    cJSON* r = cJSON_CreateObject();
    cJSON* arr = cJSON_AddArrayToObject(r, "folders");
    std::vector<std::string> names;
    if (DIR* d = opendir(sdcard::AUDIO_DIR)) {
        while (struct dirent* e = readdir(d)) {
            if (e->d_type == DT_DIR && e->d_name[0] != '.') names.push_back(e->d_name);
        }
        closedir(d);
    }
    std::sort(names.begin(), names.end(), util::natural_less);
    for (const auto& n : names) cJSON_AddItemToArray(arr, cJSON_CreateString(n.c_str()));
    return send_json(req, r);
}

// ---------------------------------------------------------------- Steuerung
esp_err_t h_control(httpd_req_t* req) {
    cJSON* j = read_json(req);
    if (!j) return send_result(req, false, "Ungueltige Anfrage");
    std::string cmd = jstr(j, "cmd");
    std::string uid = jstr(j, "uid");
    int value = jint(j, "value", 0);
    cJSON_Delete(j);
    WebCmd wc;
    if (cmd == "playpause") wc = WebCmd::PlayPause;
    else if (cmd == "stop") wc = WebCmd::Stop;
    else if (cmd == "next") wc = WebCmd::Next;
    else if (cmd == "prev") wc = WebCmd::Prev;
    else if (cmd == "playtag") wc = WebCmd::PlayTag;
    else if (cmd == "volume") wc = WebCmd::VolumeSet;
    else return send_result(req, false, "Befehl unbekannt");
    int32_t packed = static_cast<int32_t>(wc) | (util::clamp_int(value, 0, audio_out::VOLUME_STEPS) << 8);
    events::post(EvType::WebCommand, packed, uid.c_str());
    return send_result(req, true);
}

// ---------------------------------------------------------------- Einstellungen
esp_err_t h_settings_get(httpd_req_t* req) {
    Settings c = settings::get();
    cJSON* r = cJSON_CreateObject();
    cJSON_AddStringToObject(r, "wifi_ssid", c.wifi_ssid.c_str());
    cJSON_AddStringToObject(r, "device_name", c.device_name.c_str());
    cJSON_AddStringToObject(r, "spotify_client_id", c.spotify_client_id.c_str());
    cJSON_AddNumberToObject(r, "volume_start", c.volume_start);
    cJSON_AddNumberToObject(r, "volume_max_speaker", c.volume_max_speaker);
    cJSON_AddNumberToObject(r, "volume_max_headphone", c.volume_max_headphone);
    cJSON_AddNumberToObject(r, "idle_sleep_min", c.idle_sleep_min);
    return send_json(req, r);  // WLAN-Passwort wird nie ausgeliefert
}

esp_err_t h_settings_post(httpd_req_t* req) {
    app::touch();
    cJSON* j = read_json(req);
    if (!j) return send_result(req, false, "Ungueltige Anfrage");
    Settings c = settings::get();
    Settings old = c;
    if (cJSON_GetObjectItem(j, "wifi_ssid")) c.wifi_ssid = jstr(j, "wifi_ssid");
    std::string pass = jstr(j, "wifi_pass");
    if (!pass.empty()) c.wifi_pass = pass;  // leer = unveraendert
    std::string name = jstr(j, "device_name");
    if (!name.empty()) c.device_name = name.substr(0, 32);
    if (cJSON_GetObjectItem(j, "spotify_client_id")) c.spotify_client_id = jstr(j, "spotify_client_id");
    c.volume_start = util::clamp_int(jint(j, "volume_start", c.volume_start), 0, audio_out::VOLUME_STEPS);
    c.volume_max_speaker = util::clamp_int(jint(j, "volume_max_speaker", c.volume_max_speaker), 1, audio_out::VOLUME_STEPS);
    c.volume_max_headphone = util::clamp_int(jint(j, "volume_max_headphone", c.volume_max_headphone), 1, audio_out::VOLUME_STEPS);
    c.idle_sleep_min = util::clamp_int(jint(j, "idle_sleep_min", c.idle_sleep_min), 0, 600);
    cJSON_Delete(j);

    if (settings::save(c) != ESP_OK) return send_result(req, false, "Speichern fehlgeschlagen");
    audio_out::set_limits(c.volume_max_speaker, c.volume_max_headphone);

    bool restart = c.wifi_ssid != old.wifi_ssid || c.wifi_pass != old.wifi_pass || c.device_name != old.device_name;
    if (c.spotify_client_id != old.spotify_client_id) spotify_auth::unlink();  // Token gehoert zur alten App
    cJSON* r = cJSON_CreateObject();
    cJSON_AddBoolToObject(r, "ok", true);
    cJSON_AddBoolToObject(r, "restart", restart);
    esp_err_t err = send_json(req, r);
    if (restart) restart_later();
    return err;
}

esp_err_t h_restart(httpd_req_t* req) {
    send_result(req, true);
    restart_later();
    return ESP_OK;
}

// ---------------------------------------------------------------- Bluetooth-Kopfhoerer
esp_err_t h_bt_get(httpd_req_t* req) {
    app::touch();
    bt_link::Status bs = bt_link::status();
    cJSON* r = cJSON_CreateObject();
    cJSON_AddStringToObject(r, "state", bt_link::state_name(bs.state));
    cJSON_AddStringToObject(r, "paired_mac", bs.paired_mac.c_str());
    cJSON_AddStringToObject(r, "paired_name", bs.paired_name.c_str());
    cJSON_AddBoolToObject(r, "scanning", bs.scanning);
    cJSON_AddStringToObject(r, "version", bs.version.c_str());
    cJSON_AddStringToObject(r, "error", bs.error.c_str());
    cJSON* arr = cJSON_AddArrayToObject(r, "found");
    for (const auto& d : bs.found) {
        cJSON* o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "mac", d.mac.c_str());
        cJSON_AddStringToObject(o, "name", d.name.c_str());
        cJSON_AddNumberToObject(o, "rssi", d.rssi);
        cJSON_AddItemToArray(arr, o);
    }
    return send_json(req, r);
}

esp_err_t h_bt_scan(httpd_req_t* req) {
    app::touch();
    bt_link::start_scan();
    return send_result(req, true);
}

esp_err_t h_bt_pair(httpd_req_t* req) {
    app::touch();
    cJSON* j = read_json(req);
    if (!j) return send_result(req, false, "Ungueltige Anfrage");
    std::string mac = jstr(j, "mac");
    std::string name = jstr(j, "name");
    cJSON_Delete(j);
    for (auto& c : mac) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    esp_err_t err = bt_link::pair(mac, name);
    if (err == ESP_ERR_INVALID_ARG) return send_result(req, false, "Ungueltige Bluetooth-Adresse");
    return send_result(req, err == ESP_OK, err == ESP_OK ? "" : "Speichern fehlgeschlagen");
}

esp_err_t h_bt_forget(httpd_req_t* req) {
    app::touch();
    bt_link::forget();
    return send_result(req, true);
}

// ---------------------------------------------------------------- Spotify
esp_err_t h_spotify_login(httpd_req_t* req) {
    std::string url = spotify_auth::begin_login();
    if (url.empty()) return send_result(req, false, "Zuerst die Client-ID speichern");
    cJSON* r = cJSON_CreateObject();
    cJSON_AddBoolToObject(r, "ok", true);
    cJSON_AddStringToObject(r, "url", url.c_str());
    return send_json(req, r);
}

esp_err_t h_spotify_callback(httpd_req_t* req) {
    cJSON* j = read_json(req);
    if (!j) return send_result(req, false, "Ungueltige Anfrage");
    std::string pasted = jstr(j, "url");
    cJSON_Delete(j);
    std::string error;
    esp_err_t err = spotify_auth::finish_login(pasted, error);
    return send_result(req, err == ESP_OK, error);
}

esp_err_t h_spotify_unlink(httpd_req_t* req) {
    spotify_auth::unlink();
    return send_result(req, true);
}

// Spotify-Connect-Zeroconf (die Spotify-App koppelt sich so mit der Box)
esp_err_t h_zeroconf_get(httpd_req_t* req) {
    std::string info = spotify_rx::zeroconf_info();
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, info.c_str());
}

esp_err_t h_zeroconf_post(httpd_req_t* req) {
    std::string body;
    if (!read_body(req, body)) return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "zu gross");
    bool ok = spotify_rx::zeroconf_add_user(util::parse_form(body));
    cJSON* r = cJSON_CreateObject();
    cJSON_AddNumberToObject(r, "status", ok ? 101 : 202);
    cJSON_AddNumberToObject(r, "spotifyError", 0);
    cJSON_AddStringToObject(r, "statusString", ok ? "ERROR-OK" : "ERROR-LOGIN-FAILED");
    return send_json(req, r);
}

void reg(httpd_handle_t server, const char* uri, httpd_method_t method, esp_err_t (*fn)(httpd_req_t*)) {
    httpd_uri_t u = {};
    u.uri = uri;
    u.method = method;
    u.handler = fn;
    httpd_register_uri_handler(server, &u);
}
}  // namespace

esp_err_t start() {
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.max_uri_handlers = 24;
    cfg.stack_size = 8192;
    cfg.lru_purge_enable = true;
    cfg.core_id = 0;
    httpd_handle_t server = nullptr;
    esp_err_t err = httpd_start(&server, &cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Webserver: %s", esp_err_to_name(err));
        return err;
    }
    reg(server, "/", HTTP_GET, h_index);
    reg(server, "/api/status", HTTP_GET, h_status);
    reg(server, "/api/tags", HTTP_GET, h_tags_get);
    reg(server, "/api/tags", HTTP_POST, h_tags_post);
    reg(server, "/api/tags", HTTP_DELETE, h_tags_delete);
    reg(server, "/api/folders", HTTP_GET, h_folders);
    reg(server, "/api/control", HTTP_POST, h_control);
    reg(server, "/api/settings", HTTP_GET, h_settings_get);
    reg(server, "/api/settings", HTTP_POST, h_settings_post);
    reg(server, "/api/restart", HTTP_POST, h_restart);
    reg(server, "/api/bt", HTTP_GET, h_bt_get);
    reg(server, "/api/bt/scan", HTTP_POST, h_bt_scan);
    reg(server, "/api/bt/pair", HTTP_POST, h_bt_pair);
    reg(server, "/api/bt/forget", HTTP_POST, h_bt_forget);
    reg(server, "/api/spotify/login", HTTP_GET, h_spotify_login);
    reg(server, "/api/spotify/callback", HTTP_POST, h_spotify_callback);
    reg(server, "/api/spotify/unlink", HTTP_POST, h_spotify_unlink);
    reg(server, "/spotify_info", HTTP_GET, h_zeroconf_get);
    reg(server, "/spotify_info", HTTP_POST, h_zeroconf_post);
    ESP_LOGI(TAG, "Weboberflaeche: http://musikbox.local");
    return ESP_OK;
}
}  // namespace web_ui

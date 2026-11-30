#include "spotify_api.h"

#include <cctype>
#include <mutex>

#include "cJSON.h"
#include "esp_log.h"
#include "http_util.h"
#include "spotify_auth.h"
#include "util.h"

namespace spotify_api {
namespace {
const char* TAG = "sp_api";
// Die PC-Simulation kann auf einen Testserver umlenken
#ifndef MB_SPOTIFY_API_BASE
#define MB_SPOTIFY_API_BASE "https://api.spotify.com/v1"
#endif
const char* const API = MB_SPOTIFY_API_BASE;

std::mutex s_mutex;   // ein Aufruf nach dem anderen ueber die gehaltene Verbindung
HttpsClient s_client;

bool iequals(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    }
    return true;
}

std::string json_string(const cJSON* obj, const char* key) {
    const cJSON* v = obj ? cJSON_GetObjectItemCaseSensitive(obj, key) : nullptr;
    return cJSON_IsString(v) && v->valuestring ? v->valuestring : "";
}

// Fuehrt einen API-Aufruf aus; erneuert das Token einmal bei HTTP 401.
esp_err_t call(esp_http_client_method_t method, const std::string& path, const std::string& body, HttpResult& res) {
    std::lock_guard<std::mutex> lock(s_mutex);
    for (int attempt = 0; attempt < 2; ++attempt) {
        std::string token;
        if (spotify_auth::access_token(token, attempt > 0) != ESP_OK) return ERR_NOT_LINKED;
        // PUT/POST immer mit Body senden: Spotify verlangt sonst Content-Length
        bool needs_body = method == HTTP_METHOD_PUT || method == HTTP_METHOD_POST;
        std::string payload = body.empty() && needs_body ? "{}" : body;
        res = s_client.request(method, std::string(API) + path, payload,
                               payload.empty() ? nullptr : "application/json", token);
        if (res.err != ESP_OK) return res.err;
        if (res.status != 401) break;
        ESP_LOGW(TAG, "Token abgelaufen, erneuere");
    }
    if (res.ok()) return ESP_OK;
    switch (res.status) {
        case 401: return ERR_NOT_LINKED;
        case 403: return ERR_FORBIDDEN;
        case 404: return ERR_NO_DEVICE;
        case 429: return ERR_RATE_LIMIT;
        default:
            ESP_LOGE(TAG, "%s -> HTTP %d: %.200s", path.c_str(), res.status, res.body.c_str());
            return ESP_FAIL;
    }
}

std::string device_query(const std::string& device_id) {
    return device_id.empty() ? "" : "device_id=" + util::url_encode(device_id);
}
}  // namespace

esp_err_t find_device(const std::string& name, std::string& id_out, std::string* seen) {
    HttpResult res;
    esp_err_t err = call(HTTP_METHOD_GET, "/me/player/devices", "", res);
    if (err != ESP_OK) return err;
    cJSON* root = cJSON_Parse(res.body.c_str());
    if (!root) return ESP_FAIL;
    err = ERR_NO_DEVICE;
    const cJSON* devices = cJSON_GetObjectItemCaseSensitive(root, "devices");
    const cJSON* d;
    if (seen) seen->clear();
    cJSON_ArrayForEach(d, devices) {
        if (seen) {
            if (!seen->empty()) *seen += ", ";
            *seen += "'" + json_string(d, "name") + "'";
        }
        if (iequals(json_string(d, "name"), name)) {
            id_out = json_string(d, "id");
            if (!id_out.empty()) err = ESP_OK;
            break;
        }
    }
    cJSON_Delete(root);
    return err;
}

esp_err_t play(const std::string& device_id, const std::string& uri, const std::string& offset_item,
               uint32_t position_ms) {
    std::string norm, kind;
    if (!util::parse_spotify_uri(uri, norm, kind)) return ESP_ERR_INVALID_ARG;

    cJSON* body = cJSON_CreateObject();
    if (util::spotify_kind_is_context(kind)) {
        cJSON_AddStringToObject(body, "context_uri", norm.c_str());
        // Spotify erlaubt "offset" nur fuer Alben und Playlists
        if (!offset_item.empty() && (kind == "album" || kind == "playlist")) {
            cJSON* off = cJSON_AddObjectToObject(body, "offset");
            cJSON_AddStringToObject(off, "uri", offset_item.c_str());
            if (position_ms > 0) cJSON_AddNumberToObject(body, "position_ms", position_ms);
        }
    } else {
        cJSON* uris = cJSON_AddArrayToObject(body, "uris");
        cJSON_AddItemToArray(uris, cJSON_CreateString(norm.c_str()));
        if (position_ms > 0 && offset_item == norm) cJSON_AddNumberToObject(body, "position_ms", position_ms);
    }
    char* txt = cJSON_PrintUnformatted(body);
    cJSON_Delete(body);
    if (!txt) return ESP_ERR_NO_MEM;
    std::string payload(txt);
    cJSON_free(txt);

    HttpResult res;
    return call(HTTP_METHOD_PUT, "/me/player/play?" + device_query(device_id), payload, res);
}

esp_err_t resume(const std::string& device_id) {
    HttpResult res;
    return call(HTTP_METHOD_PUT, "/me/player/play?" + device_query(device_id), "", res);
}

esp_err_t pause(const std::string& device_id) {
    HttpResult res;
    return call(HTTP_METHOD_PUT, "/me/player/pause?" + device_query(device_id), "", res);
}

esp_err_t next(const std::string& device_id) {
    HttpResult res;
    return call(HTTP_METHOD_POST, "/me/player/next?" + device_query(device_id), "", res);
}

esp_err_t previous(const std::string& device_id) {
    HttpResult res;
    return call(HTTP_METHOD_POST, "/me/player/previous?" + device_query(device_id), "", res);
}

esp_err_t set_shuffle(const std::string& device_id, bool on) {
    HttpResult res;
    std::string q = std::string("/me/player/shuffle?state=") + (on ? "true" : "false");
    if (!device_id.empty()) q += "&" + device_query(device_id);
    return call(HTTP_METHOD_PUT, q, "", res);
}

esp_err_t get_state(PlaybackState& out) {
    out = PlaybackState{};
    HttpResult res;
    esp_err_t err = call(HTTP_METHOD_GET, "/me/player?additional_types=track,episode", "", res);
    if (err != ESP_OK) return err;
    if (res.status == 204 || res.body.empty()) return ESP_OK;  // keine aktive Wiedergabe
    cJSON* root = cJSON_Parse(res.body.c_str());
    if (!root) return ESP_FAIL;
    out.active = true;
    const cJSON* playing = cJSON_GetObjectItemCaseSensitive(root, "is_playing");
    out.is_playing = cJSON_IsTrue(playing);
    const cJSON* progress = cJSON_GetObjectItemCaseSensitive(root, "progress_ms");
    if (cJSON_IsNumber(progress) && progress->valuedouble > 0) out.progress_ms = static_cast<uint32_t>(progress->valuedouble);
    const cJSON* device = cJSON_GetObjectItemCaseSensitive(root, "device");
    out.device_id = json_string(device, "id");
    out.device_name = json_string(device, "name");
    out.context_uri = json_string(cJSON_GetObjectItemCaseSensitive(root, "context"), "uri");
    out.item_uri = json_string(cJSON_GetObjectItemCaseSensitive(root, "item"), "uri");
    cJSON_Delete(root);
    return ESP_OK;
}

const char* error_text(esp_err_t err) {
    switch (err) {
        case ESP_OK: return "OK";
        case ERR_NOT_LINKED: return "Spotify nicht verbunden";
        case ERR_NO_DEVICE: return "Musikbox ist bei Spotify nicht sichtbar";
        case ERR_FORBIDDEN: return "Von Spotify abgelehnt (Premium? Inhalt verfuegbar?)";
        case ERR_RATE_LIMIT: return "Zu viele Anfragen, kurz warten";
        case ESP_ERR_INVALID_ARG: return "Ungueltiger Spotify-Link";
        default: return "Netzwerk- oder Serverfehler";
    }
}
}  // namespace spotify_api

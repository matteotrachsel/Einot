#include "spotify_auth.h"

#include <mutex>

#include "cJSON.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "http_util.h"
// SHA-256: mbedTLS 3 (ESP-IDF 5) hat mbedtls/sha256.h, mbedTLS 4 (ESP-IDF 6) nur noch PSA
#if __has_include("mbedtls/sha256.h")
#include "mbedtls/sha256.h"
#define MB_SHA256_LEGACY 1
#else
#include "psa/crypto.h"
#endif
#include "settings.h"
#include "util.h"

namespace spotify_auth {

namespace {
void sha256(const std::string& in, uint8_t out[32]) {
    const auto* p = reinterpret_cast<const unsigned char*>(in.data());
#ifdef MB_SHA256_LEGACY
    mbedtls_sha256(p, in.size(), out, 0);
#else
    psa_crypto_init();  // mehrfach aufrufen ist erlaubt
    size_t len = 0;
    psa_hash_compute(PSA_ALG_SHA_256, p, in.size(), out, 32, &len);
#endif
}
}  // namespace
namespace {
const char* TAG = "sp_auth";
#ifndef MB_SPOTIFY_ACCOUNTS_BASE
#define MB_SPOTIFY_ACCOUNTS_BASE "https://accounts.spotify.com"
#endif
std::string token_url() { return std::string(MB_SPOTIFY_ACCOUNTS_BASE) + "/api/token"; }

std::mutex s_mutex;
std::string s_verifier;
std::string s_state;
std::string s_access;
int64_t s_access_expires_us = 0;

std::string random_b64url(size_t bytes) {
    uint8_t buf[64];
    if (bytes > sizeof(buf)) bytes = sizeof(buf);
    esp_fill_random(buf, bytes);
    return util::base64url_encode(buf, bytes);
}

// Aufrufer haelt s_mutex. Wertet die Token-Antwort aus und speichert sie.
esp_err_t handle_token_response(const HttpResult& res, std::string& error) {
    cJSON* root = cJSON_Parse(res.body.c_str());
    if (!res.ok() || !root) {
        std::string desc;
        if (root) {
            const cJSON* e = cJSON_GetObjectItemCaseSensitive(root, "error_description");
            const cJSON* code = cJSON_GetObjectItemCaseSensitive(root, "error");
            if (cJSON_IsString(e)) desc = e->valuestring;
            else if (cJSON_IsString(code)) desc = code->valuestring;
        }
        error = "Spotify lehnt ab (HTTP " + std::to_string(res.status) + (desc.empty() ? "" : ": " + desc) + ")";
        if (root) cJSON_Delete(root);
        return res.status == 400 ? ESP_ERR_INVALID_ARG : ESP_FAIL;
    }
    const cJSON* access = cJSON_GetObjectItemCaseSensitive(root, "access_token");
    const cJSON* expires = cJSON_GetObjectItemCaseSensitive(root, "expires_in");
    const cJSON* refresh = cJSON_GetObjectItemCaseSensitive(root, "refresh_token");
    if (!cJSON_IsString(access)) {
        cJSON_Delete(root);
        error = "Antwort ohne access_token";
        return ESP_FAIL;
    }
    s_access = access->valuestring;
    int secs = cJSON_IsNumber(expires) ? expires->valueint : 3600;
    s_access_expires_us = esp_timer_get_time() + int64_t(secs) * 1000000;
    // Spotify kann bei jeder Erneuerung ein neues Refresh-Token ausgeben
    if (cJSON_IsString(refresh) && refresh->valuestring[0]) {
        settings::set_secret(settings::KEY_SPOTIFY_REFRESH, refresh->valuestring);
    }
    cJSON_Delete(root);
    return ESP_OK;
}

esp_err_t post_token(const std::string& form, std::string& error) {
    HttpsClient client;
    HttpResult res = client.request(HTTP_METHOD_POST, token_url(), form, "application/x-www-form-urlencoded");
    if (res.err != ESP_OK) {
        error = std::string("Keine Verbindung zu Spotify: ") + esp_err_to_name(res.err);
        return res.err;
    }
    return handle_token_response(res, error);
}
}  // namespace

std::string begin_login() {
    Settings cfg = settings::get();
    if (cfg.spotify_client_id.empty()) return {};

    std::lock_guard<std::mutex> lock(s_mutex);
    s_verifier = random_b64url(64);  // 86 Zeichen, erlaubt sind 43..128
    s_state = random_b64url(16);
    uint8_t hash[32];
    sha256(s_verifier, hash);
    std::string challenge = util::base64url_encode(hash, sizeof(hash));

    return std::string(MB_SPOTIFY_ACCOUNTS_BASE) + "/authorize?response_type=code" +
           "&client_id=" + util::url_encode(cfg.spotify_client_id) +
           "&redirect_uri=" + util::url_encode(REDIRECT_URI) +
           "&code_challenge_method=S256&code_challenge=" + challenge +
           "&state=" + s_state +
           "&scope=" + util::url_encode(SCOPES);
}

esp_err_t finish_login(const std::string& pasted, std::string& error) {
    Settings cfg = settings::get();
    std::string code, state;
    if (pasted.find('=') != std::string::npos) {
        std::string err = util::query_param(pasted, "error");
        if (!err.empty()) {
            error = "Spotify-Anmeldung abgebrochen: " + err;
            return ESP_ERR_INVALID_ARG;
        }
        code = util::query_param(pasted, "code");
        state = util::query_param(pasted, "state");
    } else {
        code = pasted;  // nur der Code eingefuegt
    }

    std::lock_guard<std::mutex> lock(s_mutex);
    if (code.empty()) {
        error = "In der Adresse fehlt der Code (code=...)";
        return ESP_ERR_INVALID_ARG;
    }
    if (s_verifier.empty()) {
        error = "Bitte zuerst 'Mit Spotify verbinden' klicken";
        return ESP_ERR_INVALID_STATE;
    }
    if (!state.empty() && state != s_state) {
        error = "Die Adresse gehoert zu einem aelteren Anmeldeversuch";
        return ESP_ERR_INVALID_ARG;
    }
    std::string form = "grant_type=authorization_code&code=" + util::url_encode(code) +
                       "&redirect_uri=" + util::url_encode(REDIRECT_URI) +
                       "&client_id=" + util::url_encode(cfg.spotify_client_id) +
                       "&code_verifier=" + s_verifier;
    esp_err_t err = post_token(form, error);
    if (err == ESP_OK) {
        s_verifier.clear();
        s_state.clear();
        ESP_LOGI(TAG, "Spotify verbunden");
    }
    return err;
}

bool linked() { return !settings::get_secret(settings::KEY_SPOTIFY_REFRESH).empty(); }

esp_err_t access_token(std::string& out, bool force_refresh) {
    std::lock_guard<std::mutex> lock(s_mutex);
    int64_t now = esp_timer_get_time();
    if (!force_refresh && !s_access.empty() && now < s_access_expires_us - 60LL * 1000000) {
        out = s_access;
        return ESP_OK;
    }
    std::string refresh = settings::get_secret(settings::KEY_SPOTIFY_REFRESH);
    Settings cfg = settings::get();
    if (refresh.empty() || cfg.spotify_client_id.empty()) return ESP_ERR_INVALID_STATE;

    std::string form = "grant_type=refresh_token&refresh_token=" + util::url_encode(refresh) +
                       "&client_id=" + util::url_encode(cfg.spotify_client_id);
    std::string error;
    esp_err_t err = post_token(form, error);
    if (err == ESP_ERR_INVALID_ARG) {
        // invalid_grant: Zugriff wurde in Spotify entzogen -> neu verbinden noetig
        ESP_LOGE(TAG, "Refresh-Token ungueltig: %s", error.c_str());
        settings::erase_secret(settings::KEY_SPOTIFY_REFRESH);
        s_access.clear();
        return ESP_ERR_INVALID_STATE;
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Token-Erneuerung fehlgeschlagen: %s", error.c_str());
        return err;
    }
    out = s_access;
    return ESP_OK;
}

void unlink() {
    std::lock_guard<std::mutex> lock(s_mutex);
    settings::erase_secret(settings::KEY_SPOTIFY_REFRESH);
    s_access.clear();
    s_access_expires_us = 0;
}
}  // namespace spotify_auth

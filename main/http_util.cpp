#include "http_util.h"

#include "esp_crt_bundle.h"
#include "esp_log.h"

namespace {
const char* TAG = "https";
constexpr size_t MAX_BODY = 128 * 1024;
}

HttpsClient::~HttpsClient() { reset(); }

void HttpsClient::reset() {
    if (handle_) {
        esp_http_client_cleanup(handle_);
        handle_ = nullptr;
    }
}

esp_err_t HttpsClient::on_event(esp_http_client_event_t* evt) {
    auto* self = static_cast<HttpsClient*>(evt->user_data);
    if (evt->event_id == HTTP_EVENT_ON_DATA && self && evt->data_len > 0) {
        if (self->response_.size() + evt->data_len <= MAX_BODY) {
            self->response_.append(static_cast<const char*>(evt->data), evt->data_len);
        }
    }
    return ESP_OK;
}

bool HttpsClient::ensure(const std::string& url) {
    if (handle_) return true;
    esp_http_client_config_t cfg = {};
    cfg.url = url.c_str();
    cfg.timeout_ms = 10000;
    cfg.buffer_size = 2048;
    cfg.buffer_size_tx = 2048;
    cfg.keep_alive_enable = true;
    cfg.crt_bundle_attach = esp_crt_bundle_attach;
    cfg.event_handler = &HttpsClient::on_event;
    cfg.user_data = this;
    cfg.user_agent = "Musikbox/1.0";
    handle_ = esp_http_client_init(&cfg);
    return handle_ != nullptr;
}

HttpResult HttpsClient::request(esp_http_client_method_t method, const std::string& url, const std::string& body,
                                const char* content_type, const std::string& bearer) {
    HttpResult res;
    for (int attempt = 0; attempt < 2; ++attempt) {
        if (!ensure(url)) {
            res.err = ESP_ERR_NO_MEM;
            return res;
        }
        esp_http_client_set_url(handle_, url.c_str());
        esp_http_client_set_method(handle_, method);
        if (!bearer.empty()) {
            std::string auth = "Bearer " + bearer;
            esp_http_client_set_header(handle_, "Authorization", auth.c_str());
        } else {
            esp_http_client_delete_header(handle_, "Authorization");
        }
        if (content_type) {
            esp_http_client_set_header(handle_, "Content-Type", content_type);
        } else {
            esp_http_client_delete_header(handle_, "Content-Type");
        }
        esp_http_client_set_post_field(handle_, body.empty() ? nullptr : body.data(), static_cast<int>(body.size()));

        response_.clear();
        res.err = esp_http_client_perform(handle_);
        if (res.err == ESP_OK) {
            res.status = esp_http_client_get_status_code(handle_);
            res.body = std::move(response_);
            response_.clear();
            return res;
        }
        // Gehaltene Verbindung vom Server geschlossen o. ae.: einmal frisch versuchen
        ESP_LOGW(TAG, "Anfrage fehlgeschlagen (%s), neuer Versuch", esp_err_to_name(res.err));
        reset();
    }
    return res;
}

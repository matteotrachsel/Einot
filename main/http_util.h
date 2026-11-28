#pragma once
// Kleiner HTTPS-Client mit gehaltener Verbindung (Keep-Alive), damit nicht jeder
// Spotify-Aufruf einen neuen TLS-Handshake (ca. 1 s) kostet.
#include <string>

#include "esp_err.h"
#include "esp_http_client.h"

struct HttpResult {
    esp_err_t err = ESP_FAIL;
    int status = 0;
    std::string body;
    bool ok() const { return err == ESP_OK && status >= 200 && status < 300; }
};

class HttpsClient {
public:
    HttpsClient() = default;
    ~HttpsClient();
    HttpsClient(const HttpsClient&) = delete;
    HttpsClient& operator=(const HttpsClient&) = delete;

    // body leer = ohne Body; bearer leer = ohne Authorization-Header
    HttpResult request(esp_http_client_method_t method, const std::string& url, const std::string& body = "",
                       const char* content_type = nullptr, const std::string& bearer = "");

private:
    bool ensure(const std::string& url);
    void reset();
    static esp_err_t on_event(esp_http_client_event_t* evt);

    esp_http_client_handle_t handle_ = nullptr;
    std::string response_;
};

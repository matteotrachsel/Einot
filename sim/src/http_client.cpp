// esp_http_client-Nachbildung mit libcurl.
// Zwei Betriebsarten wie im Original:
//  - perform(): ganze Anfrage, Daten ueber HTTP_EVENT_ON_DATA (Spotify-Web-API)
//  - open()/fetch_headers()/read(): schrittweises Lesen (Internetradio)
// Weiterleitungen folgt libcurl selbst; esp_http_client_set_redirection ist daher leer.
#include <curl/curl.h>

#include <cstring>
#include <map>
#include <mutex>
#include <string>

#include "esp_http_client.h"
#include "esp_log.h"
#include "sim.h"

namespace {
struct Client {
    CURL* easy = nullptr;
    CURLM* multi = nullptr;
    bool in_multi = false;
    std::string url;
    esp_http_client_method_t method = HTTP_METHOD_GET;
    std::map<std::string, std::string> headers;
    std::string post;
    bool has_post = false;
    http_event_handle_cb handler = nullptr;
    void* user_data = nullptr;
    int timeout_ms = 10000;
    std::string user_agent = "Musikbox-Sim/1.0";
    curl_slist* slist = nullptr;

    long status = 0;
    bool streaming = false;
    bool headers_done = false;
    bool done = false;
    CURLcode result = CURLE_OK;
    std::string buffer;
    size_t read_pos = 0;
};

void global_init() {
    static std::once_flag once;
    std::call_once(once, [] { curl_global_init(CURL_GLOBAL_DEFAULT); });
}

size_t write_cb(char* data, size_t size, size_t n, void* user) {
    auto* c = static_cast<Client*>(user);
    size_t len = size * n;
    if (c->streaming) {
        c->buffer.append(data, len);
    } else if (c->handler) {
        esp_http_client_event_t ev = {};
        ev.event_id = HTTP_EVENT_ON_DATA;
        ev.client = c;
        ev.data = data;
        ev.data_len = static_cast<int>(len);
        ev.user_data = c->user_data;
        c->handler(&ev);
    }
    return len;
}

size_t header_cb(char* data, size_t size, size_t n, void* user) {
    auto* c = static_cast<Client*>(user);
    size_t len = size * n;
    if (len <= 2 && (len == 0 || data[0] == '\r' || data[0] == '\n')) {
        long code = 0;
        curl_easy_getinfo(c->easy, CURLINFO_RESPONSE_CODE, &code);
        // Bei Weiterleitungen folgt libcurl; erst die endgueltige Antwort zaehlt
        if (code < 300 || code >= 400) {
            c->status = code;
            c->headers_done = true;
        }
    }
    return len;
}

void configure(Client* c) {
    curl_easy_reset(c->easy);  // Optionen zuruecksetzen, gehaltene Verbindungen bleiben
    curl_easy_setopt(c->easy, CURLOPT_URL, c->url.c_str());
    curl_easy_setopt(c->easy, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c->easy, CURLOPT_MAXREDIRS, 5L);
    curl_easy_setopt(c->easy, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(c->easy, CURLOPT_USERAGENT, c->user_agent.c_str());
    curl_easy_setopt(c->easy, CURLOPT_CONNECTTIMEOUT_MS, static_cast<long>(c->timeout_ms));
    curl_easy_setopt(c->easy, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(c->easy, CURLOPT_WRITEDATA, c);
    curl_easy_setopt(c->easy, CURLOPT_HEADERFUNCTION, header_cb);
    curl_easy_setopt(c->easy, CURLOPT_HEADERDATA, c);
    if (!c->streaming) curl_easy_setopt(c->easy, CURLOPT_TIMEOUT_MS, static_cast<long>(c->timeout_ms) * 2);

    if (c->slist) {
        curl_slist_free_all(c->slist);
        c->slist = nullptr;
    }
    for (const auto& h : c->headers) c->slist = curl_slist_append(c->slist, (h.first + ": " + h.second).c_str());
    c->slist = curl_slist_append(c->slist, "Expect:");  // kein "100-continue"
    curl_easy_setopt(c->easy, CURLOPT_HTTPHEADER, c->slist);

    switch (c->method) {
        case HTTP_METHOD_GET:
            curl_easy_setopt(c->easy, CURLOPT_HTTPGET, 1L);
            break;
        case HTTP_METHOD_POST:
            curl_easy_setopt(c->easy, CURLOPT_POST, 1L);
            break;
        case HTTP_METHOD_PUT:
            curl_easy_setopt(c->easy, CURLOPT_CUSTOMREQUEST, "PUT");
            break;
        case HTTP_METHOD_DELETE:
            curl_easy_setopt(c->easy, CURLOPT_CUSTOMREQUEST, "DELETE");
            break;
    }
    if (c->method != HTTP_METHOD_GET) {
        curl_easy_setopt(c->easy, CURLOPT_POSTFIELDS, c->has_post ? c->post.c_str() : "");
        curl_easy_setopt(c->easy, CURLOPT_POSTFIELDSIZE, static_cast<long>(c->has_post ? c->post.size() : 0));
    }
    c->status = 0;
    c->headers_done = false;
    c->done = false;
    c->result = CURLE_OK;
    c->buffer.clear();
    c->read_pos = 0;
}

// Ein Stueck weiterarbeiten (Stream-Modus)
void pump(Client* c) {
    int running = 0;
    curl_multi_perform(c->multi, &running);
    if (!running) {
        int left = 0;
        while (CURLMsg* msg = curl_multi_info_read(c->multi, &left)) {
            if (msg->msg == CURLMSG_DONE) c->result = msg->data.result;
        }
        c->done = true;
        if (!c->headers_done) {
            curl_easy_getinfo(c->easy, CURLINFO_RESPONSE_CODE, &c->status);
            c->headers_done = true;
        }
        return;
    }
    curl_multi_wait(c->multi, nullptr, 0, 100, nullptr);
}

void detach(Client* c) {
    if (c->in_multi) {
        curl_multi_remove_handle(c->multi, c->easy);
        c->in_multi = false;
    }
}
}  // namespace

esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t* cfg) {
    global_init();
    auto* c = new Client;
    c->easy = curl_easy_init();
    c->multi = curl_multi_init();
    if (cfg->url) c->url = cfg->url;
    if (cfg->timeout_ms > 0) c->timeout_ms = cfg->timeout_ms;
    if (cfg->user_agent) c->user_agent = cfg->user_agent;
    c->handler = cfg->event_handler;
    c->user_data = cfg->user_data;
    return c;
}

esp_err_t esp_http_client_cleanup(esp_http_client_handle_t h) {
    auto* c = static_cast<Client*>(h);
    detach(c);
    if (c->slist) curl_slist_free_all(c->slist);
    curl_easy_cleanup(c->easy);
    curl_multi_cleanup(c->multi);
    delete c;
    return ESP_OK;
}

esp_err_t esp_http_client_set_url(esp_http_client_handle_t h, const char* url) {
    static_cast<Client*>(h)->url = url;
    return ESP_OK;
}

esp_err_t esp_http_client_set_method(esp_http_client_handle_t h, esp_http_client_method_t m) {
    static_cast<Client*>(h)->method = m;
    return ESP_OK;
}

esp_err_t esp_http_client_set_header(esp_http_client_handle_t h, const char* k, const char* v) {
    static_cast<Client*>(h)->headers[k] = v;
    return ESP_OK;
}

esp_err_t esp_http_client_delete_header(esp_http_client_handle_t h, const char* k) {
    static_cast<Client*>(h)->headers.erase(k);
    return ESP_OK;
}

esp_err_t esp_http_client_set_post_field(esp_http_client_handle_t h, const char* data, int len) {
    auto* c = static_cast<Client*>(h);
    c->has_post = data != nullptr;
    c->post = data ? std::string(data, len) : std::string();
    return ESP_OK;
}

esp_err_t esp_http_client_perform(esp_http_client_handle_t h) {
    auto* c = static_cast<Client*>(h);
    detach(c);
    c->streaming = false;
    configure(c);
    CURLcode rc = curl_easy_perform(c->easy);
    curl_easy_getinfo(c->easy, CURLINFO_RESPONSE_CODE, &c->status);
    if (rc != CURLE_OK) {
        sim_log('W', "sim", "HTTP %s: %s", c->url.c_str(), curl_easy_strerror(rc));
        return ESP_FAIL;
    }
    return ESP_OK;
}

esp_err_t esp_http_client_open(esp_http_client_handle_t h, int) {
    auto* c = static_cast<Client*>(h);
    detach(c);
    c->streaming = true;
    configure(c);
    curl_easy_setopt(c->easy, CURLOPT_LOW_SPEED_LIMIT, 1L);
    curl_easy_setopt(c->easy, CURLOPT_LOW_SPEED_TIME, 15L);
    curl_multi_add_handle(c->multi, c->easy);
    c->in_multi = true;
    // Verbindung aufbauen und Kopfzeilen abwarten
    while (!c->headers_done && !c->done) pump(c);
    if (c->done && c->result != CURLE_OK) {
        sim_log('W', "sim", "Stream %s: %s", c->url.c_str(), curl_easy_strerror(c->result));
        return ESP_FAIL;
    }
    return ESP_OK;
}

int64_t esp_http_client_fetch_headers(esp_http_client_handle_t h) {
    auto* c = static_cast<Client*>(h);
    curl_off_t len = -1;
    curl_easy_getinfo(c->easy, CURLINFO_CONTENT_LENGTH_DOWNLOAD_T, &len);
    return len;
}

int esp_http_client_get_status_code(esp_http_client_handle_t h) { return static_cast<int>(static_cast<Client*>(h)->status); }

esp_err_t esp_http_client_set_redirection(esp_http_client_handle_t) { return ESP_OK; }

int esp_http_client_read(esp_http_client_handle_t h, char* buf, int len) {
    auto* c = static_cast<Client*>(h);
    while (c->read_pos >= c->buffer.size() && !c->done) {
        if (c->read_pos > 0) {
            c->buffer.clear();
            c->read_pos = 0;
        }
        pump(c);
    }
    size_t avail = c->buffer.size() - c->read_pos;
    if (avail == 0) return c->result == CURLE_OK ? 0 : -1;
    size_t n = avail < size_t(len) ? avail : size_t(len);
    memcpy(buf, c->buffer.data() + c->read_pos, n);
    c->read_pos += n;
    return static_cast<int>(n);
}

esp_err_t esp_http_client_close(esp_http_client_handle_t h) {
    detach(static_cast<Client*>(h));
    return ESP_OK;
}

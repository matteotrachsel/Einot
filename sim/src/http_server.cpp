// Kleiner HTTP/1.1-Server (eine Verbindung pro Anfrage) fuer
//  - die Weboberflaeche der Firmware (esp_http_server-Nachbildung, Port 8080)
//  - das Bedienpanel der Simulation (Port 8081)
// Standardmaessig nur auf 127.0.0.1; MB_SIM_LISTEN_ALL=1 oeffnet fuer das Heimnetz.
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "esp_http_server.h"
#include "esp_log.h"
#include "sim.h"

namespace sim {
namespace {
bool send_all(int fd, const std::string& data) {
    size_t off = 0;
    while (off < data.size()) {
        ssize_t n = ::send(fd, data.data() + off, data.size() - off, 0);
        if (n <= 0) return false;
        off += static_cast<size_t>(n);
    }
    return true;
}

void handle_connection(int fd, void (*dispatch)(const HttpRequest&, HttpResponse&)) {
    std::string raw;
    char buf[4096];
    size_t header_end = std::string::npos;
    while (header_end == std::string::npos && raw.size() < 65536) {
        ssize_t n = ::recv(fd, buf, sizeof(buf), 0);
        if (n <= 0) {
            ::close(fd);
            return;
        }
        raw.append(buf, n);
        header_end = raw.find("\r\n\r\n");
    }
    if (header_end == std::string::npos) {
        ::close(fd);
        return;
    }
    HttpRequest req;
    std::string head = raw.substr(0, header_end);
    size_t sp1 = head.find(' '), sp2 = head.find(' ', sp1 + 1);
    if (sp1 == std::string::npos || sp2 == std::string::npos) {
        ::close(fd);
        return;
    }
    req.method = head.substr(0, sp1);
    std::string target = head.substr(sp1 + 1, sp2 - sp1 - 1);
    size_t q = target.find('?');
    req.path = target.substr(0, q);
    if (q != std::string::npos) req.query = target.substr(q + 1);

    size_t content_length = 0;
    size_t pos = head.find("\r\n");
    while (pos != std::string::npos && pos < head.size()) {
        size_t next = head.find("\r\n", pos + 2);
        std::string line = head.substr(pos + 2, (next == std::string::npos ? head.size() : next) - pos - 2);
        size_t colon = line.find(':');
        if (colon != std::string::npos) {
            std::string key = line.substr(0, colon);
            for (auto& ch : key) ch = static_cast<char>(tolower(ch));
            if (key == "content-length") content_length = strtoul(line.c_str() + colon + 1, nullptr, 10);
        }
        pos = next;
    }
    if (content_length > 1024 * 1024) {
        ::close(fd);
        return;
    }
    req.body = raw.substr(header_end + 4);
    while (req.body.size() < content_length) {
        ssize_t n = ::recv(fd, buf, sizeof(buf), 0);
        if (n <= 0) break;
        req.body.append(buf, n);
    }
    if (req.body.size() > content_length) req.body.resize(content_length);

    HttpResponse resp;
    dispatch(req, resp);
    std::string out = "HTTP/1.1 " + resp.status + "\r\nContent-Type: " + resp.type +
                      "\r\nContent-Length: " + std::to_string(resp.body.size()) + "\r\nConnection: close\r\n";
    for (const auto& h : resp.headers) out += h.first + ": " + h.second + "\r\n";
    out += "\r\n";
    out += resp.body;
    send_all(fd, out);
    ::close(fd);
}
}  // namespace

bool start_http_server(int port, void (*dispatch)(const HttpRequest&, HttpResponse&), const char* name) {
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return false;
    fcntl(fd, F_SETFD, FD_CLOEXEC);  // beim simulierten Neustart (exec) nicht vererben
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port));
    const char* all = getenv("MB_SIM_LISTEN_ALL");
    addr.sin_addr.s_addr = (all && strcmp(all, "1") == 0) ? htonl(INADDR_ANY) : htonl(INADDR_LOOPBACK);
    // Nach einem simulierten Neustart kann der Port noch kurz belegt sein
    bool bound = false;
    for (int i = 0; i < 50 && !bound; ++i) {
        bound = ::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0;
        if (!bound) std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    if (!bound || ::listen(fd, 16) != 0) {
        sim_log('E', "sim", "%s: Port %d nicht verfuegbar", name, port);
        ::close(fd);
        return false;
    }
    std::thread([fd, dispatch] {
        while (true) {
            int c = ::accept(fd, nullptr, nullptr);
            if (c < 0) continue;
            fcntl(c, F_SETFD, FD_CLOEXEC);
            std::thread(handle_connection, c, dispatch).detach();
        }
    }).detach();
    return true;
}
}  // namespace sim

// ======================================================================== esp_http_server
namespace {
struct Route {
    std::string uri;
    httpd_method_t method;
    esp_err_t (*handler)(httpd_req_t*);
};
std::mutex s_routes_mutex;
std::vector<Route> s_routes;

struct ReqCtx {
    const sim::HttpRequest* in;
    sim::HttpResponse* out;
    size_t body_pos = 0;
};

ReqCtx* ctx(httpd_req_t* r) { return static_cast<ReqCtx*>(r->aux); }

bool method_matches(httpd_method_t m, const std::string& s) {
    return (m == HTTP_GET && s == "GET") || (m == HTTP_POST && s == "POST") || (m == HTTP_DELETE && s == "DELETE") ||
           (m == HTTP_PUT && s == "PUT") || (m == HTTP_HEAD && s == "HEAD");
}

void firmware_dispatch(const sim::HttpRequest& in, sim::HttpResponse& out) {
    esp_err_t (*handler)(httpd_req_t*) = nullptr;
    bool path_known = false;
    {
        std::lock_guard<std::mutex> lock(s_routes_mutex);
        for (const auto& r : s_routes) {
            if (r.uri != in.path) continue;
            path_known = true;
            if (method_matches(r.method, in.method)) handler = r.handler;
        }
    }
    if (!handler) {
        out.status = path_known ? "405 Method Not Allowed" : "404 Not Found";
        out.body = out.status;
        return;
    }
    ReqCtx c{&in, &out};
    httpd_req_t req = {};
    req.content_len = in.body.size();
    req.aux = &c;
    handler(&req);
}
}  // namespace

esp_err_t httpd_start(httpd_handle_t* out, const httpd_config_t*) {
    int port = sim::firmware_http_port();
    if (!sim::start_http_server(port, firmware_dispatch, "Weboberflaeche")) return ESP_FAIL;
    static int dummy;
    *out = &dummy;
    return ESP_OK;
}

esp_err_t httpd_register_uri_handler(httpd_handle_t, const httpd_uri_t* u) {
    std::lock_guard<std::mutex> lock(s_routes_mutex);
    s_routes.push_back({u->uri, u->method, u->handler});
    return ESP_OK;
}

int httpd_req_recv(httpd_req_t* r, char* buf, size_t len) {
    ReqCtx* c = ctx(r);
    size_t left = c->in->body.size() - c->body_pos;
    size_t n = left < len ? left : len;
    memcpy(buf, c->in->body.data() + c->body_pos, n);
    c->body_pos += n;
    return static_cast<int>(n);
}

esp_err_t httpd_resp_set_status(httpd_req_t* r, const char* status) {
    ctx(r)->out->status = status;
    return ESP_OK;
}

esp_err_t httpd_resp_set_type(httpd_req_t* r, const char* type) {
    ctx(r)->out->type = type;
    return ESP_OK;
}

esp_err_t httpd_resp_set_hdr(httpd_req_t* r, const char* k, const char* v) {
    ctx(r)->out->headers.emplace_back(k, v);
    return ESP_OK;
}

esp_err_t httpd_resp_send(httpd_req_t* r, const char* buf, ssize_t len) {
    ctx(r)->out->body.assign(buf, len < 0 ? strlen(buf) : static_cast<size_t>(len));
    return ESP_OK;
}

esp_err_t httpd_resp_sendstr(httpd_req_t* r, const char* s) { return httpd_resp_send(r, s, -1); }

esp_err_t httpd_resp_send_err(httpd_req_t* r, httpd_err_code_t code, const char* msg) {
    ctx(r)->out->status = code == HTTPD_400_BAD_REQUEST ? "400 Bad Request" : (code == HTTPD_404_NOT_FOUND ? "404 Not Found" : "500 Internal Server Error");
    ctx(r)->out->body = msg ? msg : "";
    return ESP_OK;
}

size_t httpd_req_get_url_query_len(httpd_req_t* r) { return ctx(r)->in->query.size(); }

esp_err_t httpd_req_get_url_query_str(httpd_req_t* r, char* buf, size_t len) {
    const std::string& q = ctx(r)->in->query;
    if (q.empty()) return ESP_ERR_NOT_FOUND;
    if (len == 0) return ESP_ERR_INVALID_ARG;
    size_t n = q.size() < len - 1 ? q.size() : len - 1;
    memcpy(buf, q.data(), n);
    buf[n] = '\0';
    return ESP_OK;
}

esp_err_t httpd_query_key_value(const char* query, const char* key, char* val, size_t len) {
    std::string q = query, k = key;
    size_t pos = 0;
    while (pos <= q.size()) {
        size_t amp = q.find('&', pos);
        if (amp == std::string::npos) amp = q.size();
        std::string pair = q.substr(pos, amp - pos);
        size_t eq = pair.find('=');
        if (pair.substr(0, eq) == k) {
            std::string v = eq == std::string::npos ? "" : pair.substr(eq + 1);
            size_t n = v.size() < len - 1 ? v.size() : len - 1;
            memcpy(val, v.data(), n);
            val[n] = '\0';
            return ESP_OK;
        }
        pos = amp + 1;
    }
    return ESP_ERR_NOT_FOUND;
}

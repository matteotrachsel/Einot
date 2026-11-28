// NVS-Nachbildung: Schluessel/Wert-Speicher, persistent in sim_data/nvs.txt
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>
#include <string>

#include "nvs.h"
#include "nvs_flash.h"
#include "sim.h"

namespace {
struct Value {
    char type;  // 's' Text, 'u' Zahl
    std::string str;
    uint32_t num = 0;
};

std::mutex s_mutex;
std::map<std::string, std::map<std::string, Value>> s_store;  // Namespace -> Schluessel -> Wert
std::map<nvs_handle_t, std::string> s_handles;
nvs_handle_t s_next = 1;
bool s_loaded = false;

std::string hex(const std::string& s) {
    static const char* d = "0123456789abcdef";
    std::string out;
    for (unsigned char c : s) {
        out.push_back(d[c >> 4]);
        out.push_back(d[c & 15]);
    }
    return out;
}

std::string unhex(const std::string& s) {
    std::string out;
    for (size_t i = 0; i + 1 < s.size(); i += 2) out.push_back(static_cast<char>(std::stoi(s.substr(i, 2), nullptr, 16)));
    return out;
}

void load() {
    if (s_loaded) return;
    s_loaded = true;
    std::ifstream f(sim::data_path("nvs.txt"));
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream ls(line);
        std::string ns, key, type, val;
        if (!(ls >> ns >> key >> type)) continue;
        ls >> val;
        Value v;
        v.type = type[0];
        if (v.type == 's') v.str = unhex(val);
        else v.num = static_cast<uint32_t>(std::stoul(val.empty() ? "0" : val));
        s_store[ns][key] = v;
    }
}

void persist() {
    std::ofstream f(sim::data_path("nvs.txt"), std::ios::trunc);
    for (const auto& ns : s_store) {
        for (const auto& kv : ns.second) {
            f << ns.first << " " << kv.first << " " << kv.second.type << " ";
            if (kv.second.type == 's') f << hex(kv.second.str);
            else f << kv.second.num;
            f << "\n";
        }
    }
}

Value* find(nvs_handle_t h, const char* key) {
    auto it = s_handles.find(h);
    if (it == s_handles.end()) return nullptr;
    auto ns = s_store.find(it->second);
    if (ns == s_store.end()) return nullptr;
    auto kv = ns->second.find(key);
    return kv == ns->second.end() ? nullptr : &kv->second;
}

esp_err_t set(nvs_handle_t h, const char* key, const Value& v) {
    auto it = s_handles.find(h);
    if (it == s_handles.end()) return ESP_ERR_INVALID_ARG;
    s_store[it->second][key] = v;
    return ESP_OK;
}
}  // namespace

esp_err_t nvs_flash_init() {
    std::lock_guard<std::mutex> lock(s_mutex);
    load();
    return ESP_OK;
}

esp_err_t nvs_flash_erase() {
    std::lock_guard<std::mutex> lock(s_mutex);
    s_store.clear();
    persist();
    return ESP_OK;
}

esp_err_t nvs_open(const char* ns, nvs_open_mode_t mode, nvs_handle_t* out) {
    std::lock_guard<std::mutex> lock(s_mutex);
    load();
    if (mode == NVS_READONLY && s_store.find(ns) == s_store.end()) return ESP_ERR_NVS_NOT_FOUND;
    *out = s_next++;
    s_handles[*out] = ns;
    return ESP_OK;
}

void nvs_close(nvs_handle_t h) {
    std::lock_guard<std::mutex> lock(s_mutex);
    s_handles.erase(h);
}

esp_err_t nvs_get_str(nvs_handle_t h, const char* key, char* out, size_t* len) {
    std::lock_guard<std::mutex> lock(s_mutex);
    Value* v = find(h, key);
    if (!v || v->type != 's') return ESP_ERR_NVS_NOT_FOUND;
    size_t need = v->str.size() + 1;
    if (!out) {
        *len = need;
        return ESP_OK;
    }
    if (*len < need) return ESP_ERR_INVALID_SIZE;
    memcpy(out, v->str.c_str(), need);
    *len = need;
    return ESP_OK;
}

esp_err_t nvs_set_str(nvs_handle_t h, const char* key, const char* value) {
    std::lock_guard<std::mutex> lock(s_mutex);
    Value v;
    v.type = 's';
    v.str = value;
    return set(h, key, v);
}

template <typename T>
static esp_err_t get_num(nvs_handle_t h, const char* key, T* out) {
    std::lock_guard<std::mutex> lock(s_mutex);
    Value* v = find(h, key);
    if (!v || v->type != 'u') return ESP_ERR_NVS_NOT_FOUND;
    *out = static_cast<T>(v->num);
    return ESP_OK;
}

template <typename T>
static esp_err_t set_num(nvs_handle_t h, const char* key, T value) {
    std::lock_guard<std::mutex> lock(s_mutex);
    Value v;
    v.type = 'u';
    v.num = value;
    return set(h, key, v);
}

esp_err_t nvs_get_u8(nvs_handle_t h, const char* key, uint8_t* out) { return get_num(h, key, out); }
esp_err_t nvs_set_u8(nvs_handle_t h, const char* key, uint8_t v) { return set_num(h, key, v); }
esp_err_t nvs_get_u16(nvs_handle_t h, const char* key, uint16_t* out) { return get_num(h, key, out); }
esp_err_t nvs_set_u16(nvs_handle_t h, const char* key, uint16_t v) { return set_num(h, key, v); }

esp_err_t nvs_commit(nvs_handle_t) {
    std::lock_guard<std::mutex> lock(s_mutex);
    persist();
    return ESP_OK;
}

esp_err_t nvs_erase_key(nvs_handle_t h, const char* key) {
    std::lock_guard<std::mutex> lock(s_mutex);
    auto it = s_handles.find(h);
    if (it == s_handles.end()) return ESP_ERR_INVALID_ARG;
    return s_store[it->second].erase(key) ? ESP_OK : ESP_ERR_NVS_NOT_FOUND;
}

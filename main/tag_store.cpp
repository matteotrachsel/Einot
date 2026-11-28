#include "tag_store.h"

#include <cstdio>
#include <map>
#include <memory>
#include <mutex>

#include "cJSON.h"
#include "esp_log.h"
#include "sdcard.h"
#include "util.h"

namespace tags {
namespace {
const char* TAG = "tags";
std::mutex s_mutex;
std::map<std::string, TagEntry> s_tags;
std::map<std::string, ResumeInfo> s_resume;
bool s_resume_dirty = false;

std::string tags_path() { return std::string(sdcard::DATA_DIR) + "/tags.json"; }
std::string resume_path() { return std::string(sdcard::DATA_DIR) + "/resume.json"; }

struct JsonDeleter {
    void operator()(cJSON* j) const { cJSON_Delete(j); }
};
using JsonPtr = std::unique_ptr<cJSON, JsonDeleter>;

std::string read_file(const std::string& path) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return {};
    std::string data;
    char buf[512];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) data.append(buf, n);
    fclose(f);
    return data;
}

// Erst in Hilfsdatei schreiben, dann umbenennen: bei Stromausfall bleibt die alte Datei heil
esp_err_t write_file_atomic(const std::string& path, const std::string& data) {
    std::string tmp = path + ".tmp";
    FILE* f = fopen(tmp.c_str(), "wb");
    if (!f) return ESP_FAIL;
    size_t w = fwrite(data.data(), 1, data.size(), f);
    fflush(f);
    fclose(f);
    if (w != data.size()) {
        ::remove(tmp.c_str());
        return ESP_FAIL;
    }
    ::remove(path.c_str());  // FAT: rename ueberschreibt nicht
    return rename(tmp.c_str(), path.c_str()) == 0 ? ESP_OK : ESP_FAIL;
}

std::string json_str(const cJSON* obj, const char* key) {
    const cJSON* v = cJSON_GetObjectItemCaseSensitive(obj, key);
    return cJSON_IsString(v) && v->valuestring ? v->valuestring : "";
}

uint32_t json_u32(const cJSON* obj, const char* key) {
    const cJSON* v = cJSON_GetObjectItemCaseSensitive(obj, key);
    return cJSON_IsNumber(v) && v->valuedouble > 0 ? static_cast<uint32_t>(v->valuedouble) : 0;
}

// Aufrufer haelt s_mutex
esp_err_t save_tags_locked() {
    JsonPtr root(cJSON_CreateObject());
    cJSON_AddNumberToObject(root.get(), "version", 1);
    cJSON* arr = cJSON_AddArrayToObject(root.get(), "tags");
    for (const auto& kv : s_tags) {
        const TagEntry& e = kv.second;
        cJSON* o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "uid", e.uid.c_str());
        cJSON_AddStringToObject(o, "name", e.name.c_str());
        cJSON_AddStringToObject(o, "type", type_name(e.type));
        cJSON_AddStringToObject(o, "target", e.target.c_str());
        cJSON_AddStringToObject(o, "mode", mode_name(e.mode));
        cJSON_AddItemToArray(arr, o);
    }
    char* txt = cJSON_Print(root.get());
    if (!txt) return ESP_ERR_NO_MEM;
    std::string data(txt);
    cJSON_free(txt);
    esp_err_t err = write_file_atomic(tags_path(), data);
    if (err != ESP_OK) ESP_LOGE(TAG, "tags.json konnte nicht gespeichert werden");
    return err;
}
}  // namespace

const char* type_name(TagType t) {
    switch (t) {
        case TagType::Folder: return "folder";
        case TagType::Stream: return "stream";
        case TagType::Spotify: return "spotify";
        case TagType::Command: return "command";
    }
    return "folder";
}

bool parse_type(const std::string& s, TagType& t) {
    if (s == "folder") t = TagType::Folder;
    else if (s == "stream") t = TagType::Stream;
    else if (s == "spotify") t = TagType::Spotify;
    else if (s == "command") t = TagType::Command;
    else return false;
    return true;
}

const char* mode_name(TagMode m) {
    switch (m) {
        case TagMode::Audiobook: return "audiobook";
        case TagMode::Playlist: return "playlist";
        case TagMode::Shuffle: return "shuffle";
    }
    return "audiobook";
}

bool parse_mode(const std::string& s, TagMode& m) {
    if (s == "audiobook" || s.empty()) m = TagMode::Audiobook;
    else if (s == "playlist") m = TagMode::Playlist;
    else if (s == "shuffle") m = TagMode::Shuffle;
    else return false;
    return true;
}

bool validate(TagEntry& e, std::string& error) {
    if (e.uid.empty() || e.uid.size() > 20) {
        error = "Ungueltige Tag-ID";
        return false;
    }
    if (e.name.size() > 64) e.name.resize(64);
    switch (e.type) {
        case TagType::Folder:
            while (!e.target.empty() && (e.target.back() == '/' || e.target.back() == ' ')) e.target.pop_back();
            if (e.target.empty() || !util::is_safe_relative_path(e.target)) {
                error = "Ordner muss ein Unterordner von /audio sein";
                return false;
            }
            break;
        case TagType::Stream:
            if (e.target.rfind("http://", 0) != 0 && e.target.rfind("https://", 0) != 0) {
                error = "Stream-Adresse muss mit http:// oder https:// beginnen";
                return false;
            }
            break;
        case TagType::Spotify: {
            std::string uri, kind;
            if (!util::parse_spotify_uri(e.target, uri, kind)) {
                error = "Kein gueltiger Spotify-Link (Album, Playlist, Titel, Hoerbuch ...)";
                return false;
            }
            e.target = uri;
            break;
        }
        case TagType::Command:
            if (e.target != "stop" && e.target.rfind("sleep:", 0) != 0 && e.target != "battery") {
                error = "Befehl unbekannt (erlaubt: stop, battery, sleep:<Minuten>)";
                return false;
            }
            break;
    }
    return true;
}

esp_err_t init() {
    std::lock_guard<std::mutex> lock(s_mutex);
    s_tags.clear();
    s_resume.clear();

    std::string data = read_file(tags_path());
    if (!data.empty()) {
        JsonPtr root(cJSON_Parse(data.c_str()));
        const cJSON* arr = root ? cJSON_GetObjectItemCaseSensitive(root.get(), "tags") : nullptr;
        if (!cJSON_IsArray(arr)) {
            // Defekte Datei beiseitelegen, damit sie beim naechsten Speichern nicht verloren geht
            std::string backup = tags_path() + ".defekt";
            ::remove(backup.c_str());
            rename(tags_path().c_str(), backup.c_str());
            ESP_LOGE(TAG, "tags.json ist beschaedigt, gesichert als tags.json.defekt");
        } else {
            const cJSON* o;
            cJSON_ArrayForEach(o, arr) {
                TagEntry e;
                e.uid = json_str(o, "uid");
                e.name = json_str(o, "name");
                e.target = json_str(o, "target");
                std::string err;
                if (!parse_type(json_str(o, "type"), e.type) || !parse_mode(json_str(o, "mode"), e.mode) ||
                    !validate(e, err)) {
                    ESP_LOGW(TAG, "Eintrag %s uebersprungen: %s", e.uid.c_str(), err.c_str());
                    continue;
                }
                s_tags[e.uid] = e;
            }
        }
    }

    data = read_file(resume_path());
    if (!data.empty()) {
        JsonPtr root(cJSON_Parse(data.c_str()));
        if (root && cJSON_IsObject(root.get())) {
            const cJSON* o;
            cJSON_ArrayForEach(o, root.get()) {
                if (!o->string) continue;
                ResumeInfo r;
                r.track = json_u32(o, "track");
                r.offset = json_u32(o, "offset");
                r.sp_item = json_str(o, "sp_item");
                r.sp_position_ms = json_u32(o, "sp_ms");
                s_resume[o->string] = r;
            }
        }
    }
    ESP_LOGI(TAG, "%u Tags geladen", static_cast<unsigned>(s_tags.size()));
    return ESP_OK;
}

bool find(const std::string& uid, TagEntry& out) {
    std::lock_guard<std::mutex> lock(s_mutex);
    auto it = s_tags.find(uid);
    if (it == s_tags.end()) return false;
    out = it->second;
    return true;
}

std::vector<TagEntry> all() {
    std::lock_guard<std::mutex> lock(s_mutex);
    std::vector<TagEntry> v;
    v.reserve(s_tags.size());
    for (const auto& kv : s_tags) v.push_back(kv.second);
    return v;
}

esp_err_t put(const TagEntry& entry) {
    std::lock_guard<std::mutex> lock(s_mutex);
    auto old = s_tags.find(entry.uid);
    bool content_changed = old == s_tags.end() || old->second.target != entry.target || old->second.type != entry.type;
    s_tags[entry.uid] = entry;
    if (content_changed) {
        s_resume.erase(entry.uid);
        s_resume_dirty = true;
    }
    return save_tags_locked();
}

esp_err_t remove(const std::string& uid) {
    std::lock_guard<std::mutex> lock(s_mutex);
    if (s_tags.erase(uid) == 0) return ESP_ERR_NOT_FOUND;
    s_resume.erase(uid);
    s_resume_dirty = true;
    return save_tags_locked();
}

bool get_resume(const std::string& uid, ResumeInfo& out) {
    std::lock_guard<std::mutex> lock(s_mutex);
    auto it = s_resume.find(uid);
    if (it == s_resume.end()) return false;
    out = it->second;
    return true;
}

void set_resume(const std::string& uid, const ResumeInfo& info) {
    std::lock_guard<std::mutex> lock(s_mutex);
    s_resume[uid] = info;
    s_resume_dirty = true;
}

void clear_resume(const std::string& uid) {
    std::lock_guard<std::mutex> lock(s_mutex);
    if (s_resume.erase(uid)) s_resume_dirty = true;
}

esp_err_t flush_resume() {
    std::lock_guard<std::mutex> lock(s_mutex);
    if (!s_resume_dirty) return ESP_OK;
    JsonPtr root(cJSON_CreateObject());
    for (const auto& kv : s_resume) {
        cJSON* o = cJSON_CreateObject();
        cJSON_AddNumberToObject(o, "track", kv.second.track);
        cJSON_AddNumberToObject(o, "offset", kv.second.offset);
        if (!kv.second.sp_item.empty()) {
            cJSON_AddStringToObject(o, "sp_item", kv.second.sp_item.c_str());
            cJSON_AddNumberToObject(o, "sp_ms", kv.second.sp_position_ms);
        }
        cJSON_AddItemToObject(root.get(), kv.first.c_str(), o);
    }
    char* txt = cJSON_PrintUnformatted(root.get());
    if (!txt) return ESP_ERR_NO_MEM;
    std::string data(txt);
    cJSON_free(txt);
    esp_err_t err = write_file_atomic(resume_path(), data);
    if (err == ESP_OK) s_resume_dirty = false;
    return err;
}
}  // namespace tags

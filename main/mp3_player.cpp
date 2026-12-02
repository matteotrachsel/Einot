#include "mp3_player.h"

#include <dirent.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

#include "audio_output.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_random.h"
#include "events.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "mp3dec.h"
#include "util.h"

namespace player {
namespace {
const char* TAG = "player";
constexpr int INBUF_SIZE = 16 * 1024;
constexpr int REFILL_THRESHOLD = 4 * 1024;
constexpr int MAX_DECODE_ERRORS = 64;

// ---------------------------------------------------------------- Quellen
class Source {
public:
    virtual ~Source() = default;
    virtual int read(uint8_t* buf, int len) = 0;  // >0 Bytes, 0 Ende, <0 Fehler
    virtual uint32_t position() const { return 0; }
};

class FileSource : public Source {
public:
    ~FileSource() override {
        if (f_) fclose(f_);
    }
    bool open(const std::string& path, uint32_t offset) {
        f_ = fopen(path.c_str(), "rb");
        if (!f_) return false;
        setvbuf(f_, nullptr, _IOFBF, 4096);
        uint32_t start = skip_id3();
        if (offset > start) start = offset;
        fseek(f_, start, SEEK_SET);
        fseek(f_, 0, SEEK_END);
        size_ = ftell(f_);
        fseek(f_, start, SEEK_SET);
        return true;
    }
    int read(uint8_t* buf, int len) override {
        size_t n = fread(buf, 1, len, f_);
        if (n == 0 && ferror(f_)) return -1;
        return static_cast<int>(n);
    }
    uint32_t position() const override { return f_ ? static_cast<uint32_t>(ftell(f_)) : 0; }
    uint32_t size() const { return size_; }

private:
    // ID3v2-Kopf (oft mit Coverbild) ueberspringen, sonst findet der Decoder falsche Syncs
    uint32_t skip_id3() {
        uint8_t h[10];
        if (fread(h, 1, 10, f_) != 10 || memcmp(h, "ID3", 3) != 0) return 0;
        uint32_t sz = (uint32_t(h[6] & 0x7F) << 21) | (uint32_t(h[7] & 0x7F) << 14) |
                      (uint32_t(h[8] & 0x7F) << 7) | uint32_t(h[9] & 0x7F);
        return 10 + sz + ((h[5] & 0x10) ? 10 : 0);
    }
    FILE* f_ = nullptr;
    uint32_t size_ = 0;
};

class HttpSource : public Source {
public:
    ~HttpSource() override { close(); }

    bool open(const std::string& url, int depth = 0) {
        close();
        url_ = url;
        esp_http_client_config_t cfg = {};
        cfg.url = url.c_str();
        cfg.timeout_ms = 8000;
        cfg.buffer_size = 4096;
        cfg.user_agent = "Musikbox/1.0";
        cfg.crt_bundle_attach = esp_crt_bundle_attach;
        cfg.keep_alive_enable = true;
        client_ = esp_http_client_init(&cfg);
        if (!client_) return false;

        int status = 0;
        for (int hop = 0; hop < 5; ++hop) {
            if (esp_http_client_open(client_, 0) != ESP_OK) return fail("Verbindung fehlgeschlagen");
            esp_http_client_fetch_headers(client_);
            status = esp_http_client_get_status_code(client_);
            if (status == 301 || status == 302 || status == 303 || status == 307 || status == 308) {
                esp_http_client_set_redirection(client_);
                esp_http_client_close(client_);
                continue;
            }
            break;
        }
        if (status != 200) {
            ESP_LOGE(TAG, "Stream antwortet mit HTTP %d", status);
            return fail("HTTP-Fehler");
        }

        // Wiedergabeliste (.m3u / .pls)? Erste Bytes ansehen und ggf. der ersten URL folgen
        int n = esp_http_client_read(client_, reinterpret_cast<char*>(peek_), sizeof(peek_) - 1);
        if (n <= 0) return fail("keine Daten");
        peek_len_ = n;
        peek_pos_ = 0;
        peek_[n] = 0;
        if (depth < 2 && looks_like_playlist()) {
            std::string next = first_url_in_playlist();
            if (next.empty()) return fail("Wiedergabeliste ohne Adresse");
            ESP_LOGI(TAG, "Wiedergabeliste -> %s", next.c_str());
            return open(next, depth + 1);
        }
        return true;
    }

    int read(uint8_t* buf, int len) override {
        int n = raw_read(buf, len);
        if (n > 0) return n;
        // Livestreams brechen gelegentlich ab: bis zu 3x neu verbinden
        for (int attempt = 0; attempt < 3; ++attempt) {
            ESP_LOGW(TAG, "Stream unterbrochen, neuer Versuch %d", attempt + 1);
            vTaskDelay(pdMS_TO_TICKS(500 * (attempt + 1)));
            std::string url = url_;
            if (open(url)) {
                n = raw_read(buf, len);
                if (n > 0) return n;
            }
        }
        return -1;
    }

    void close() {
        if (client_) {
            esp_http_client_close(client_);
            esp_http_client_cleanup(client_);
            client_ = nullptr;
        }
        peek_len_ = peek_pos_ = 0;
    }

private:
    // Erst die beim Oeffnen angesehenen Bytes, dann direkt vom Server (ohne Neuverbindung)
    int raw_read(uint8_t* buf, int len) {
        if (peek_pos_ < peek_len_) {
            int n = std::min(len, peek_len_ - peek_pos_);
            memcpy(buf, peek_ + peek_pos_, n);
            peek_pos_ += n;
            return n;
        }
        if (!client_) return -1;
        return esp_http_client_read(client_, reinterpret_cast<char*>(buf), len);
    }

    bool fail(const char* why) {
        ESP_LOGE(TAG, "Stream: %s (%s)", why, url_.c_str());
        close();
        return false;
    }
    bool looks_like_playlist() const {
        const char* p = reinterpret_cast<const char*>(peek_);
        return strncmp(p, "#EXTM3U", 7) == 0 || strncmp(p, "[playlist]", 10) == 0 ||
               strncmp(p, "http://", 7) == 0 || strncmp(p, "https://", 8) == 0 ||
               util::has_extension(url_, ".m3u") || util::has_extension(url_, ".m3u8") ||
               util::has_extension(url_, ".pls");
    }
    std::string first_url_in_playlist() const {
        std::string text(reinterpret_cast<const char*>(peek_), peek_len_);
        size_t pos = 0;
        while (pos < text.size()) {
            size_t end = text.find_first_of("\r\n", pos);
            if (end == std::string::npos) end = text.size();
            std::string line = text.substr(pos, end - pos);
            size_t eq = line.find('=');
            if (line.rfind("File", 0) == 0 && eq != std::string::npos) line = line.substr(eq + 1);
            if (line.rfind("http://", 0) == 0 || line.rfind("https://", 0) == 0) return line;
            pos = end + 1;
        }
        return {};
    }

    esp_http_client_handle_t client_ = nullptr;
    std::string url_;
    uint8_t peek_[1025];
    int peek_len_ = 0, peek_pos_ = 0;
};

// ---------------------------------------------------------------- Befehle
enum class CmdType { PlayFolder, PlayStream, Pause, Resume, Stop, Next, Prev };
struct Cmd {
    // Konstruktor statt Aggregat: ESP-IDF 6 baut mit -Werror=missing-field-initializers
    explicit Cmd(CmdType t, std::string u = {}, std::string tg = {})
        : type(t), uid(std::move(u)), target(std::move(tg)) {}
    CmdType type;
    std::string uid, target;
    bool shuffle = false;
    uint32_t track = 0, offset = 0;
};

QueueHandle_t s_queue = nullptr;
std::mutex s_status_mutex;
Status s_status;

// ---------------------------------------------------------------- Decoder-Zustand (nur Player-Task)
HMP3Decoder s_dec = nullptr;
uint8_t* s_inbuf = nullptr;
uint8_t* s_read_ptr = nullptr;
int s_bytes_left = 0;
bool s_eof = false;
bool s_need_refill = false;
int s_errors = 0;
int16_t s_pcm[MAX_NCHAN * MAX_NGRAN * MAX_NSAMP];

std::unique_ptr<Source> s_source;
std::vector<std::string> s_files;
std::string s_folder;
std::string s_stream_url;
State s_state = State::Stopped;
uint32_t s_track = 0;
std::string s_uid;
bool s_is_stream = false;

void publish_status() {
    std::lock_guard<std::mutex> lock(s_status_mutex);
    s_status.state = s_state;
    s_status.uid = s_uid;
    s_status.is_stream = s_is_stream;
    s_status.track = s_track;
    s_status.track_count = s_is_stream ? 0 : s_files.size();
    uint32_t pos = s_source ? s_source->position() : 0;
    s_status.offset = pos > uint32_t(s_bytes_left) ? pos - s_bytes_left : 0;
    if (s_is_stream) {
        s_status.title = s_stream_url;
    } else if (s_track < s_files.size()) {
        const std::string& f = s_files[s_track];
        size_t slash = f.find_last_of('/');
        std::string name = slash == std::string::npos ? f : f.substr(slash + 1);
        if (util::has_extension(name, ".mp3")) name.resize(name.size() - 4);
        s_status.title = name;
    } else {
        s_status.title.clear();
    }
}

void reset_decoder() {
    s_read_ptr = s_inbuf;
    s_bytes_left = 0;
    s_eof = false;
    s_need_refill = false;
    s_errors = 0;
}

bool list_folder(const std::string& folder, std::vector<std::string>& out) {
    out.clear();
    DIR* d = opendir(folder.c_str());
    if (!d) return false;
    struct dirent* e;
    while ((e = readdir(d)) != nullptr) {
        std::string name = e->d_name;
        if (e->d_type == DT_DIR || name.empty() || name[0] == '.') continue;  // auch macOS "._"-Dateien
        if (util::has_extension(name, ".mp3")) out.push_back(folder + "/" + name);
    }
    closedir(d);
    std::sort(out.begin(), out.end(), util::natural_less);
    return !out.empty();
}

bool open_track(uint32_t index, uint32_t offset) {
    s_source.reset();
    reset_decoder();
    if (index >= s_files.size()) return false;
    auto fs = std::make_unique<FileSource>();
    if (!fs->open(s_files[index], offset)) {
        ESP_LOGE(TAG, "Datei nicht lesbar: %s", s_files[index].c_str());
        return false;
    }
    s_track = index;
    s_source = std::move(fs);
    ESP_LOGI(TAG, "Titel %u/%u: %s", unsigned(index + 1), unsigned(s_files.size()), s_files[index].c_str());
    return true;
}

bool open_stream() {
    s_source.reset();
    reset_decoder();
    auto hs = std::make_unique<HttpSource>();
    if (!hs->open(s_stream_url)) return false;
    s_source = std::move(hs);
    return true;
}

void stop_internal() {
    s_source.reset();
    s_files.clear();
    s_state = State::Stopped;
    s_uid.clear();
    s_is_stream = false;
    reset_decoder();
}

enum class Step { Ok, TrackEnd, Error };

Step decode_step() {
    if (!s_source) return Step::Error;
    if ((s_bytes_left < REFILL_THRESHOLD || s_need_refill) && !s_eof) {
        if (s_bytes_left > 0 && s_read_ptr != s_inbuf) memmove(s_inbuf, s_read_ptr, s_bytes_left);
        s_read_ptr = s_inbuf;
        int space = INBUF_SIZE - s_bytes_left;
        if (space > 0) {
            int n = s_source->read(s_inbuf + s_bytes_left, space);
            if (n < 0) return Step::Error;
            if (n == 0) s_eof = true;
            s_bytes_left += n;
        }
        s_need_refill = false;
    }
    if (s_bytes_left <= 0) return s_eof ? Step::TrackEnd : Step::Ok;

    int off = MP3FindSyncWord(s_read_ptr, s_bytes_left);
    if (off < 0) {
        // Kein Sync im Puffer: alles bis auf das letzte Byte verwerfen
        s_read_ptr += s_bytes_left - 1;
        s_bytes_left = 1;
        if (s_eof) return Step::TrackEnd;
        s_need_refill = true;
        return Step::Ok;
    }
    s_read_ptr += off;
    s_bytes_left -= off;

    int err = MP3Decode(s_dec, &s_read_ptr, &s_bytes_left, s_pcm, 0);
    if (err == ERR_MP3_INDATA_UNDERFLOW || err == ERR_MP3_MAINDATA_UNDERFLOW) {
        if (s_eof) return Step::TrackEnd;
        s_need_refill = true;
        return Step::Ok;
    }
    if (err != ERR_MP3_NONE) {
        // Defekter Frame: ein Byte weiter neu synchronisieren
        if (s_bytes_left > 0) {
            ++s_read_ptr;
            --s_bytes_left;
        }
        if (++s_errors > MAX_DECODE_ERRORS) {
            ESP_LOGE(TAG, "Zu viele Decoderfehler (%d)", err);
            return Step::Error;
        }
        return Step::Ok;
    }
    s_errors = 0;
    MP3FrameInfo info;
    MP3GetLastFrameInfo(s_dec, &info);
    if (info.nChans > 0 && info.outputSamps > 0) {
        audio_out::write(AudioSource::Local, s_pcm, info.outputSamps / info.nChans, info.nChans, info.samprate);
    }
    return Step::Ok;
}

void handle(const Cmd& c) {
    switch (c.type) {
        case CmdType::PlayFolder: {
            stop_internal();
            s_folder = c.target;
            if (!list_folder(s_folder, s_files)) {
                ESP_LOGE(TAG, "Keine MP3-Dateien in %s", s_folder.c_str());
                events::post(EvType::PlayerError, 0, c.uid.c_str());
                break;
            }
            if (c.shuffle) {
                for (size_t i = s_files.size() - 1; i > 0; --i) {
                    size_t j = esp_random() % (i + 1);
                    std::swap(s_files[i], s_files[j]);
                }
            }
            uint32_t track = c.track < s_files.size() ? c.track : 0;
            uint32_t offset = c.track < s_files.size() ? c.offset : 0;
            s_uid = c.uid;
            s_is_stream = false;
            if (open_track(track, offset)) {
                s_state = State::Playing;
            } else {
                stop_internal();
                events::post(EvType::PlayerError, 0, c.uid.c_str());
            }
            break;
        }
        case CmdType::PlayStream:
            stop_internal();
            s_stream_url = c.target;
            s_uid = c.uid;
            s_is_stream = true;
            if (open_stream()) {
                s_state = State::Playing;
            } else {
                stop_internal();
                events::post(EvType::PlayerError, 0, c.uid.c_str());
            }
            break;
        case CmdType::Pause:
            if (s_state == State::Playing) {
                s_state = State::Paused;
                // Livestream nicht offen halten (Puffer laeuft sonst ueber); Datei bleibt offen
                if (s_is_stream) s_source.reset();
            }
            break;
        case CmdType::Resume:
            if (s_state == State::Paused) {
                if (s_is_stream && !s_source && !open_stream()) {
                    stop_internal();
                    events::post(EvType::PlayerError);
                    break;
                }
                s_state = State::Playing;
            }
            break;
        case CmdType::Stop:
            stop_internal();
            break;
        case CmdType::Next:
            if (!s_is_stream && s_state != State::Stopped && s_track + 1 < s_files.size()) {
                open_track(s_track + 1, 0);
            }
            break;
        case CmdType::Prev:
            if (!s_is_stream && s_state != State::Stopped) {
                // Nach den ersten ca. 5 s an den Titelanfang, sonst zum vorherigen Titel
                uint32_t pos = s_source ? s_source->position() : 0;
                bool restart = pos > 96 * 1024 || s_track == 0;
                open_track(restart ? s_track : s_track - 1, 0);
            }
            break;
    }
    publish_status();
}

void task(void*) {
    int status_counter = 0;
    while (true) {
        Cmd* c = nullptr;
        TickType_t wait = s_state == State::Playing ? 0 : portMAX_DELAY;
        while (xQueueReceive(s_queue, &c, wait) == pdTRUE) {
            handle(*c);
            delete c;
            wait = s_state == State::Playing ? 0 : portMAX_DELAY;
        }
        if (s_state != State::Playing) continue;

        Step st = decode_step();
        if (st == Step::TrackEnd) {
            if (!s_is_stream && s_track + 1 < s_files.size()) {
                if (!open_track(s_track + 1, 0)) st = Step::Error;
            } else {
                ESP_LOGI(TAG, "Wiedergabe zu Ende");
                std::string uid = s_uid;
                stop_internal();
                publish_status();
                events::post(EvType::PlayerFinished, 0, uid.c_str());
                continue;
            }
        }
        if (st == Step::Error) {
            std::string uid = s_uid;
            stop_internal();
            publish_status();
            events::post(EvType::PlayerError, 0, uid.c_str());
            continue;
        }
        if (++status_counter >= 40) {  // ca. 1 s
            status_counter = 0;
            publish_status();
        }
    }
}

void send(Cmd* c) {
    if (xQueueSend(s_queue, &c, pdMS_TO_TICKS(200)) != pdTRUE) delete c;
}
}  // namespace

esp_err_t init() {
    s_dec = MP3InitDecoder();
    s_inbuf = static_cast<uint8_t*>(heap_caps_malloc(INBUF_SIZE, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!s_inbuf) s_inbuf = static_cast<uint8_t*>(malloc(INBUF_SIZE));
    if (!s_dec || !s_inbuf) return ESP_ERR_NO_MEM;
    reset_decoder();
    s_queue = xQueueCreate(8, sizeof(Cmd*));
    if (!s_queue) return ESP_ERR_NO_MEM;
    return xTaskCreatePinnedToCore(task, "player", 8192, nullptr, 10, nullptr, 1) == pdPASS ? ESP_OK : ESP_FAIL;
}

void play_folder(const std::string& uid, const std::string& folder, bool shuffle, uint32_t track, uint32_t offset) {
    auto* c = new Cmd{CmdType::PlayFolder, uid, folder};
    c->shuffle = shuffle;
    c->track = track;
    c->offset = offset;
    send(c);
}

void play_stream(const std::string& uid, const std::string& url) { send(new Cmd{CmdType::PlayStream, uid, url}); }
void pause() { send(new Cmd{CmdType::Pause}); }
void resume() { send(new Cmd{CmdType::Resume}); }
void stop() { send(new Cmd{CmdType::Stop}); }
void next() { send(new Cmd{CmdType::Next}); }
void prev() { send(new Cmd{CmdType::Prev}); }

Status status() {
    std::lock_guard<std::mutex> lock(s_status_mutex);
    return s_status;
}
}  // namespace player

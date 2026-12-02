#include "util.h"

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace util {

namespace {
int hex_value(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

std::string base64_impl(const uint8_t* data, size_t len, const char* alphabet, bool pad) {
    std::string out;
    out.reserve(((len + 2) / 3) * 4);
    size_t i = 0;
    while (i + 2 < len) {
        uint32_t n = (uint32_t(data[i]) << 16) | (uint32_t(data[i + 1]) << 8) | data[i + 2];
        out.push_back(alphabet[(n >> 18) & 63]);
        out.push_back(alphabet[(n >> 12) & 63]);
        out.push_back(alphabet[(n >> 6) & 63]);
        out.push_back(alphabet[n & 63]);
        i += 3;
    }
    size_t rest = len - i;
    if (rest == 1) {
        uint32_t n = uint32_t(data[i]) << 16;
        out.push_back(alphabet[(n >> 18) & 63]);
        out.push_back(alphabet[(n >> 12) & 63]);
        if (pad) out += "==";
    } else if (rest == 2) {
        uint32_t n = (uint32_t(data[i]) << 16) | (uint32_t(data[i + 1]) << 8);
        out.push_back(alphabet[(n >> 18) & 63]);
        out.push_back(alphabet[(n >> 12) & 63]);
        out.push_back(alphabet[(n >> 6) & 63]);
        if (pad) out += "=";
    }
    return out;
}

bool is_spotify_id(const std::string& id) {
    if (id.empty() || id.size() > 64) return false;
    for (char c : id) {
        if (!std::isalnum(static_cast<unsigned char>(c))) return false;
    }
    return true;
}

bool is_known_kind(const std::string& k) {
    static const char* kinds[] = {"track", "album", "playlist", "artist", "show",
                                  "episode", "audiobook", "chapter"};
    for (const char* x : kinds) {
        if (k == x) return true;
    }
    return false;
}

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}
}  // namespace

std::string url_encode(const std::string& in) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    out.reserve(in.size() * 3);
    for (unsigned char c : in) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            out.push_back(static_cast<char>(c));
        } else {
            out.push_back('%');
            out.push_back(hex[c >> 4]);
            out.push_back(hex[c & 15]);
        }
    }
    return out;
}

std::string url_decode(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    for (size_t i = 0; i < in.size(); ++i) {
        char c = in[i];
        if (c == '+') {
            out.push_back(' ');
        } else if (c == '%' && i + 2 < in.size() && hex_value(in[i + 1]) >= 0 &&
                   hex_value(in[i + 2]) >= 0) {
            out.push_back(static_cast<char>(hex_value(in[i + 1]) * 16 + hex_value(in[i + 2])));
            i += 2;
        } else {
            out.push_back(c);
        }
    }
    return out;
}

std::string base64_encode(const uint8_t* data, size_t len) {
    return base64_impl(data, len,
                       "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/", true);
}

std::string base64url_encode(const uint8_t* data, size_t len) {
    return base64_impl(data, len,
                       "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_", false);
}

std::map<std::string, std::string> parse_form(const std::string& body) {
    std::map<std::string, std::string> out;
    size_t pos = 0;
    while (pos <= body.size()) {
        size_t amp = body.find('&', pos);
        if (amp == std::string::npos) amp = body.size();
        std::string pair = body.substr(pos, amp - pos);
        if (!pair.empty()) {
            size_t eq = pair.find('=');
            if (eq == std::string::npos) {
                out[url_decode(pair)] = "";
            } else {
                out[url_decode(pair.substr(0, eq))] = url_decode(pair.substr(eq + 1));
            }
        }
        pos = amp + 1;
    }
    return out;
}

std::string query_param(const std::string& url_or_query, const std::string& key) {
    std::string s = trim(url_or_query);
    size_t q = s.find('?');
    std::string query = (q == std::string::npos) ? s : s.substr(q + 1);
    size_t hash = query.find('#');
    if (hash != std::string::npos) query = query.substr(0, hash);
    auto form = parse_form(query);
    auto it = form.find(key);
    return it == form.end() ? std::string() : it->second;
}

bool parse_spotify_uri(const std::string& raw, std::string& uri, std::string& kind) {
    std::string in = trim(raw);
    std::string id;
    kind.clear();
    uri.clear();

    if (in.rfind("spotify:", 0) == 0) {
        // spotify:album:ID  (aeltere Form spotify:user:x:playlist:ID wird ebenfalls erkannt)
        std::vector<std::string> parts;
        size_t start = 0;
        while (true) {
            size_t c = in.find(':', start);
            parts.push_back(in.substr(start, c == std::string::npos ? std::string::npos : c - start));
            if (c == std::string::npos) break;
            start = c + 1;
        }
        if (parts.size() >= 3) {
            kind = parts[parts.size() - 2];
            id = parts.back();
        }
    } else {
        size_t host = in.find("open.spotify.com/");
        if (host == std::string::npos) return false;
        std::string path = in.substr(host + strlen("open.spotify.com/"));
        size_t cut = path.find_first_of("?#");
        if (cut != std::string::npos) path = path.substr(0, cut);
        // optionales Sprachpraefix wie "intl-de/"
        if (path.rfind("intl-", 0) == 0) {
            size_t slash = path.find('/');
            if (slash == std::string::npos) return false;
            path = path.substr(slash + 1);
        }
        // optional "embed/"
        if (path.rfind("embed/", 0) == 0) path = path.substr(6);
        size_t slash = path.find('/');
        if (slash == std::string::npos) return false;
        kind = path.substr(0, slash);
        id = path.substr(slash + 1);
        size_t trailing = id.find('/');
        if (trailing != std::string::npos) id = id.substr(0, trailing);
    }

    if (!is_known_kind(kind) || !is_spotify_id(id)) {
        kind.clear();
        return false;
    }
    uri = "spotify:" + kind + ":" + id;
    return true;
}

bool spotify_kind_is_context(const std::string& kind) {
    return kind == "album" || kind == "playlist" || kind == "artist" || kind == "show" ||
           kind == "audiobook";
}

std::string uid_to_hex(const uint8_t* uid, size_t len, bool reverse) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    out.reserve(len * 2);
    for (size_t i = 0; i < len; ++i) {
        uint8_t b = reverse ? uid[len - 1 - i] : uid[i];
        out.push_back(hex[b >> 4]);
        out.push_back(hex[b & 15]);
    }
    return out;
}

bool natural_less(const std::string& a, const std::string& b) {
    size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        unsigned char ca = static_cast<unsigned char>(a[i]);
        unsigned char cb = static_cast<unsigned char>(b[j]);
        if (std::isdigit(ca) && std::isdigit(cb)) {
            size_t si = i, sj = j;
            while (si < a.size() && a[si] == '0') ++si;
            while (sj < b.size() && b[sj] == '0') ++sj;
            size_t ei = si, ej = sj;
            while (ei < a.size() && std::isdigit(static_cast<unsigned char>(a[ei]))) ++ei;
            while (ej < b.size() && std::isdigit(static_cast<unsigned char>(b[ej]))) ++ej;
            size_t li = ei - si, lj = ej - sj;
            if (li != lj) return li < lj;
            int cmp = a.compare(si, li, b, sj, lj);
            if (cmp != 0) return cmp < 0;
            i = ei;
            j = ej;
        } else {
            int la = std::tolower(ca), lb = std::tolower(cb);
            if (la != lb) return la < lb;
            ++i;
            ++j;
        }
    }
    return (a.size() - i) < (b.size() - j);
}

bool has_extension(const std::string& name, const char* ext) {
    size_t n = strlen(ext);
    if (name.size() < n) return false;
    for (size_t k = 0; k < n; ++k) {
        if (std::tolower(static_cast<unsigned char>(name[name.size() - n + k])) !=
            std::tolower(static_cast<unsigned char>(ext[k])))
            return false;
    }
    return true;
}

bool is_safe_relative_path(const std::string& path) {
    if (path.empty()) return true;
    if (path[0] == '/' || path[0] == '\\') return false;
    size_t start = 0;
    while (start <= path.size()) {
        size_t slash = path.find_first_of("/\\", start);
        if (slash == std::string::npos) slash = path.size();
        std::string part = path.substr(start, slash - start);
        if (part == "..") return false;
        start = slash + 1;
    }
    return true;
}

bool is_bt_mac(const std::string& s) {
    if (s.size() != 17) return false;
    for (size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if (i % 3 == 2) {
            if (c != ':') return false;
        } else if (!std::isxdigit(static_cast<unsigned char>(c))) {
            return false;
        }
    }
    return true;
}

bool parse_bt_line(const std::string& raw, BtLine& out) {
    out = BtLine{};
    std::string line = raw;
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' ')) line.pop_back();
    size_t sp = line.find(' ');
    out.kind = line.substr(0, sp);
    std::string rest = sp == std::string::npos ? "" : line.substr(sp + 1);
    auto next_word = [&rest]() {
        size_t p = rest.find(' ');
        std::string w = rest.substr(0, p);
        rest = p == std::string::npos ? "" : rest.substr(p + 1);
        return w;
    };
    if (out.kind == "READY" || out.kind == "ERR" || out.kind == "LOG") {
        out.text = rest;
        return true;
    }
    if (out.kind == "SCAN_END") return rest.empty();
    if (out.kind == "KEY") {
        out.word = next_word();
        return !out.word.empty() && rest.empty();
    }
    if (out.kind == "STATE") {
        out.word = next_word();
        if (out.word.empty()) return false;
        if (!rest.empty()) {
            out.mac = next_word();
            if (!is_bt_mac(out.mac)) return false;
        }
        return true;
    }
    if (out.kind == "FOUND") {
        out.mac = next_word();
        std::string rssi = next_word();
        if (!is_bt_mac(out.mac) || rssi.empty()) return false;
        char* end = nullptr;
        long v = std::strtol(rssi.c_str(), &end, 10);
        if (*end != '\0') return false;
        out.number = static_cast<int>(v);
        out.text = rest;
        return true;
    }
    return false;
}

void resampler_reset(Resampler& rs, uint32_t in_rate, uint32_t out_rate, uint8_t channels) {
    rs.in_rate = in_rate;
    rs.out_rate = out_rate;
    rs.channels = channels == 2 ? 2 : 1;
    rs.primed = false;
    rs.frac = 0;
    rs.last[0] = rs.last[1] = 0;
}

size_t resample_linear(Resampler& rs, const int16_t* in, size_t in_frames, int16_t* out, size_t out_cap,
                       size_t* out_frames) {
    const size_t ch = rs.channels;
    size_t used = 0, made = 0;
    if (rs.in_rate == 0 || rs.out_rate == 0 || rs.in_rate == rs.out_rate) {
        // Gleiche Rate (oder unbekannt): unveraendert durchreichen
        made = in_frames < out_cap ? in_frames : out_cap;
        std::memcpy(out, in, made * ch * sizeof(int16_t));
        *out_frames = made;
        return made;
    }
    if (!rs.primed && in_frames > 0) {
        for (size_t c = 0; c < ch; ++c) rs.last[c] = in[c];
        rs.primed = true;
        rs.frac = 0;
        used = 1;
    }
    // Ausgabeframe k liegt bei Eingabeposition k * in_rate / out_rate; frac ist der Bruchteil davon
    // in Einheiten von out_rate. Zum Interpolieren braucht es den Frame danach (in[used]).
    while (made < out_cap && used < in_frames) {
        if (rs.frac >= rs.out_rate) {
            for (size_t c = 0; c < ch; ++c) rs.last[c] = in[used * ch + c];
            ++used;
            rs.frac -= rs.out_rate;
            continue;
        }
        const int16_t* next = in + used * ch;
        for (size_t c = 0; c < ch; ++c) {
            int64_t a = rs.last[c];
            int64_t d = int64_t(next[c]) - a;
            out[made * ch + c] = static_cast<int16_t>(a + d * rs.frac / rs.out_rate);
        }
        ++made;
        rs.frac += rs.in_rate;
    }
    *out_frames = made;
    return used;
}

}  // namespace util

// Host-Tests fuer util.cpp (laufen auf dem PC, ohne ESP-IDF)
//   g++ -std=c++17 -Wall -Wextra -I../../main ../../main/util.cpp test_util.cpp -o test_util && ./test_util
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "util.h"

static int g_fail = 0, g_pass = 0;

#define CHECK(cond)                                                     \
    do {                                                                \
        if (cond) {                                                     \
            ++g_pass;                                                   \
        } else {                                                        \
            ++g_fail;                                                   \
            std::printf("FEHLER %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        }                                                               \
    } while (0)

#define CHECK_EQ(a, b) CHECK(std::string(a) == std::string(b))

static void test_spotify_uri() {
    std::string uri, kind;
    CHECK(util::parse_spotify_uri("spotify:album:4aawyAB9vmqN3uQ7FjRGTy", uri, kind));
    CHECK_EQ(uri, "spotify:album:4aawyAB9vmqN3uQ7FjRGTy");
    CHECK_EQ(kind, "album");

    CHECK(util::parse_spotify_uri("https://open.spotify.com/playlist/37i9dQZF1DXcBWIGoYBM5M?si=abc123", uri, kind));
    CHECK_EQ(uri, "spotify:playlist:37i9dQZF1DXcBWIGoYBM5M");
    CHECK_EQ(kind, "playlist");

    CHECK(util::parse_spotify_uri("  https://open.spotify.com/intl-de/track/11dFghVXANMlKmJXsNCbNl  ", uri, kind));
    CHECK_EQ(uri, "spotify:track:11dFghVXANMlKmJXsNCbNl");

    CHECK(util::parse_spotify_uri("https://open.spotify.com/embed/album/abcDEF123", uri, kind));
    CHECK_EQ(uri, "spotify:album:abcDEF123");

    CHECK(util::parse_spotify_uri("spotify:user:someone:playlist:XYZ987", uri, kind));
    CHECK_EQ(uri, "spotify:playlist:XYZ987");

    CHECK(!util::parse_spotify_uri("https://example.com/album/abc", uri, kind));
    CHECK(!util::parse_spotify_uri("spotify:unknown:abc", uri, kind));
    CHECK(!util::parse_spotify_uri("spotify:album:abc$def", uri, kind));
    CHECK(!util::parse_spotify_uri("https://open.spotify.com/album", uri, kind));

    CHECK(util::spotify_kind_is_context("album"));
    CHECK(util::spotify_kind_is_context("audiobook"));
    CHECK(!util::spotify_kind_is_context("track"));
    CHECK(!util::spotify_kind_is_context("episode"));
}

static void test_url() {
    CHECK_EQ(util::url_encode("http://127.0.0.1:8888/callback"), "http%3A%2F%2F127.0.0.1%3A8888%2Fcallback");
    CHECK_EQ(util::url_encode("a b+c"), "a%20b%2Bc");
    CHECK_EQ(util::url_decode("a%20b%2Bc+d"), "a b+c d");
    CHECK_EQ(util::url_decode("bad%zz"), "bad%zz");
    CHECK_EQ(util::url_decode("end%4"), "end%4");

    CHECK_EQ(util::query_param("http://127.0.0.1:8888/callback?code=AQB-x_y&state=s1", "code"), "AQB-x_y");
    CHECK_EQ(util::query_param("http://127.0.0.1:8888/callback?code=AQB&state=s1", "state"), "s1");
    CHECK_EQ(util::query_param("code=only", "code"), "only");
    CHECK_EQ(util::query_param("http://x/cb?error=access_denied#frag", "error"), "access_denied");
    CHECK_EQ(util::query_param("http://x/cb?a=1", "code"), "");

    auto f = util::parse_form("userName=max&blob=a%2Bb%3D&empty=&flag");
    CHECK_EQ(f["userName"], "max");
    CHECK_EQ(f["blob"], "a+b=");
    CHECK(f.count("empty") == 1 && f["empty"].empty());
    CHECK(f.count("flag") == 1);
}

static void test_base64() {
    const char* in = "foobar";
    const uint8_t* p = reinterpret_cast<const uint8_t*>(in);
    CHECK_EQ(util::base64_encode(p, 0), "");
    CHECK_EQ(util::base64_encode(p, 1), "Zg==");
    CHECK_EQ(util::base64_encode(p, 2), "Zm8=");
    CHECK_EQ(util::base64_encode(p, 3), "Zm9v");
    CHECK_EQ(util::base64_encode(p, 6), "Zm9vYmFy");
    CHECK_EQ(util::base64url_encode(p, 4), "Zm9vYg");
    const uint8_t special[] = {0xfb, 0xff, 0xbf};
    CHECK_EQ(util::base64_encode(special, 3), "+/+/");
    CHECK_EQ(util::base64url_encode(special, 3), "-_-_");
}

static void test_misc() {
    const uint8_t uid[] = {0xD4, 0xC3, 0xB2, 0xA1, 0x50, 0x01, 0x04, 0xE0};
    CHECK_EQ(util::uid_to_hex(uid, 8, true), "E0040150A1B2C3D4");
    CHECK_EQ(util::uid_to_hex(uid, 2, false), "D4C3");

    CHECK(util::natural_less("Folge 2.mp3", "Folge 10.mp3"));
    CHECK(!util::natural_less("Folge 10.mp3", "Folge 2.mp3"));
    CHECK(util::natural_less("a.mp3", "B.mp3"));
    CHECK(util::natural_less("01 Intro.mp3", "2 Teil.mp3"));
    CHECK(util::natural_less("Track", "Track 1"));
    CHECK(!util::natural_less("x", "x"));

    CHECK(util::has_extension("Lied.MP3", ".mp3"));
    CHECK(!util::has_extension("mp3", ".mp3"));
    CHECK(!util::has_extension("Lied.mp3.txt", ".mp3"));

    CHECK(util::is_safe_relative_path("Globi/Folge 1"));
    CHECK(util::is_safe_relative_path(""));
    CHECK(!util::is_safe_relative_path("../system"));
    CHECK(!util::is_safe_relative_path("a/../../b"));
    CHECK(!util::is_safe_relative_path("/etc"));
    CHECK(util::is_safe_relative_path("a..b/c"));

    CHECK(util::clamp_int(25, 0, 20) == 20);
    CHECK(util::clamp_int(-3, 0, 20) == 0);
}

static void test_bt() {
    CHECK(util::is_bt_mac("00:1a:7D:da:71:13"));
    CHECK(!util::is_bt_mac("00:1a:7d:da:71"));
    CHECK(!util::is_bt_mac("00-1a-7d-da-71-13"));
    CHECK(!util::is_bt_mac("00:1a:7d:da:71:1g"));

    util::BtLine l;
    CHECK(util::parse_bt_line("READY bt_bridge 1.0\r\n", l));
    CHECK_EQ(l.kind, "READY");
    CHECK_EQ(l.text, "bt_bridge 1.0");

    CHECK(util::parse_bt_line("FOUND 00:1a:7d:da:71:13 -61 JBL JR310BT", l));
    CHECK_EQ(l.mac, "00:1a:7d:da:71:13");
    CHECK(l.number == -61);
    CHECK_EQ(l.text, "JBL JR310BT");
    CHECK(util::parse_bt_line("FOUND 00:1a:7d:da:71:13 -70", l));
    CHECK_EQ(l.text, "");
    CHECK(!util::parse_bt_line("FOUND 00:1a:7d:da:71:13 laut Name", l));
    CHECK(!util::parse_bt_line("FOUND kaputt -61 Name", l));

    CHECK(util::parse_bt_line("STATE connected 00:1a:7d:da:71:13", l));
    CHECK_EQ(l.word, "connected");
    CHECK_EQ(l.mac, "00:1a:7d:da:71:13");
    CHECK(util::parse_bt_line("STATE idle", l));
    CHECK_EQ(l.word, "idle");
    CHECK_EQ(l.mac, "");
    CHECK(!util::parse_bt_line("STATE", l));
    CHECK(!util::parse_bt_line("STATE connected xx", l));

    CHECK(util::parse_bt_line("KEY playpause", l));
    CHECK_EQ(l.word, "playpause");
    CHECK(!util::parse_bt_line("KEY", l));
    CHECK(util::parse_bt_line("SCAN_END", l));
    CHECK(util::parse_bt_line("ERR Verbindung fehlgeschlagen", l));
    CHECK_EQ(l.text, "Verbindung fehlgeschlagen");
    CHECK(!util::parse_bt_line("HALLO", l));
}

// Ganzen Strom in Stuecken von hoechstens in_step Eingabe- und out_cap Ausgabeframes umrechnen
static std::vector<int16_t> resample_all(util::Resampler& rs, const std::vector<int16_t>& in, size_t in_step,
                                         size_t out_cap) {
    const size_t ch = rs.channels;
    std::vector<int16_t> out, buf(out_cap * ch);
    size_t frames = in.size() / ch, pos = 0;
    int guard = 0;
    while (pos < frames && ++guard < 1000000) {
        size_t n = frames - pos < in_step ? frames - pos : in_step;
        size_t made = 0;
        size_t used = util::resample_linear(rs, in.data() + pos * ch, n, buf.data(), out_cap, &made);
        out.insert(out.end(), buf.begin(), buf.begin() + made * ch);
        pos += used;
    }
    return out;
}

// Nulldurchgaenge von unten nach oben zaehlen (= Frequenz bei einer Sekunde Signal)
static int rising_crossings(const std::vector<int16_t>& s, size_t ch) {
    int n = 0;
    for (size_t i = ch; i < s.size(); i += ch)
        if (s[i - ch] < 0 && s[i] >= 0) ++n;
    return n;
}

static void test_resampler() {
    util::Resampler rs;

    // Gleiche Rate: unveraendert
    util::resampler_reset(rs, 44100, 44100, 2);
    std::vector<int16_t> st = {1, -1, 2, -2, 3, -3};
    CHECK(resample_all(rs, st, 3, 16) == st);

    // 22,05 -> 44,1 kHz: doppelt so viele Frames, Zwischenwerte gemittelt. Der Wert genau beim letzten
    // Eingabeframe folgt erst mit dem naechsten Stueck (es braucht den rechten Nachbarn).
    util::resampler_reset(rs, 22050, 44100, 1);
    std::vector<int16_t> ramp = {0, 100, 200, 300};
    std::vector<int16_t> exp = {0, 50, 100, 150, 200, 250};
    CHECK(resample_all(rs, ramp, 4, 64) == exp);

    // Stereo: Kanaele unabhaengig
    util::resampler_reset(rs, 22050, 44100, 2);
    std::vector<int16_t> lr = {0, 1000, 100, 0, 200, -1000};
    std::vector<int16_t> lr_exp = {0, 1000, 50, 500, 100, 0, 150, -500};
    CHECK(resample_all(rs, lr, 3, 64) == lr_exp);

    // Grenzwerte ohne Ueberlauf
    util::resampler_reset(rs, 11025, 44100, 1);
    std::vector<int16_t> ext = {-32768, 32767, -32768};
    std::vector<int16_t> ext_out = resample_all(rs, ext, 3, 64);
    CHECK(ext_out.size() == 8);
    if (ext_out.size() == 8) CHECK(ext_out[0] == -32768 && ext_out[4] == 32767 && ext_out[7] < -16000);
    bool in_range = true;
    for (size_t i = 1; i < 4; ++i) in_range = in_range && ext_out[i] > ext_out[i - 1];
    CHECK(in_range);

    // Stueckelung (kleine Eingabe- und Ausgabepuffer) aendert nichts am Ergebnis
    const uint32_t rates[] = {8000, 11025, 12000, 16000, 22050, 24000, 32000, 48000};
    for (uint32_t rate : rates) {
        std::vector<int16_t> noise(2 * 3001);
        std::srand(rate);
        for (auto& v : noise) v = static_cast<int16_t>(std::rand() % 65536 - 32768);
        util::resampler_reset(rs, rate, 44100, 2);
        std::vector<int16_t> whole = resample_all(rs, noise, noise.size(), 100000);
        util::resampler_reset(rs, rate, 44100, 2);
        std::vector<int16_t> pieces = resample_all(rs, noise, 7, 5);
        CHECK(whole == pieces);
        // Anzahl Ausgabeframes = Eingabedauer * 44100 (auf einen Frame genau)
        double want = (3001 - 1) * 44100.0 / rate;
        CHECK(std::fabs(double(whole.size() / 2) - want) <= 1.0);
    }

    // Tonhoehe bleibt: 1 Sekunde 440 Hz bei 22,05 / 24 / 48 kHz ergibt 440 Schwingungen bei 44,1 kHz
    const uint32_t tone_rates[] = {22050, 24000, 48000};
    for (uint32_t rate : tone_rates) {
        std::vector<int16_t> sine(rate);
        for (size_t i = 0; i < sine.size(); ++i)
            sine[i] = static_cast<int16_t>(10000 * std::sin(2 * M_PI * 440.0 * (i + 0.5) / rate));
        util::resampler_reset(rs, rate, 44100, 1);
        std::vector<int16_t> o = resample_all(rs, sine, 1152, 256);
        CHECK(o.size() >= 44097 && o.size() <= 44100);
        int n = rising_crossings(o, 1);
        CHECK(n >= 439 && n <= 441);
    }

    // Zuruecksetzen verwirft den alten Strom (kein Rest des letzten Werts)
    util::resampler_reset(rs, 22050, 44100, 1);
    std::vector<int16_t> a = {5000, 5000};
    resample_all(rs, a, 2, 64);
    util::resampler_reset(rs, 22050, 44100, 1);
    std::vector<int16_t> z = {0, 0};
    std::vector<int16_t> zo = resample_all(rs, z, 2, 64);
    CHECK(zo.size() == 2 && zo[0] == 0 && zo[1] == 0);
}

int main() {
    test_spotify_uri();
    test_url();
    test_base64();
    test_misc();
    test_bt();
    test_resampler();
    std::printf("%d bestanden, %d fehlgeschlagen\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

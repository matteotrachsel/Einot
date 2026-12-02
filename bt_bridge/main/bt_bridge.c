// bt_bridge: Bluetooth-Koprozessor der Musikbox (klassischer ESP32, ESP-IDF >= 5.3)
//
// Der ESP32-S3 der Box kann kein klassisches Bluetooth. Dieser ESP32 hoert als I2S-Slave am
// Audiobus der Box mit (BCLK IO26, WS IO25, DATA IO33), rechnet bei Bedarf auf 44,1 kHz um und
// schickt den Ton per A2DP an Bluetooth-Kopfhoerer. Tasten am Kopfhoerer (AVRCP) gehen zurueck.
//
// Steuerung ueber UART1 (RX IO18 <- S3, TX IO19 -> S3), 115200 Baud, Textzeilen mit "\n":
//   S3 -> hier:  HELLO | SCAN | CONNECT <mac> | DISCONNECT | FORGET <mac> | RATE <hz>
//   hier -> S3:  READY <version> | STATE idle|connecting|connected|disconnected [<mac>]
//                FOUND <mac> <rssi> <name> | SCAN_END | KEY <taste> | ERR <text> | LOG <text>
// Gegenstelle: main/bt_link.cpp. Kopplungsschluessel speichert Bluedroid selbst im NVS.
#include <ctype.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "driver/i2s_std.h"
#include "driver/uart.h"
#include "esp_a2dp_api.h"
#include "esp_avrc_api.h"
#include "esp_bt.h"
#include "esp_bt_device.h"
#include "esp_bt_main.h"
#include "esp_gap_bt_api.h"
#include "esp_idf_version.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

#define VERSION "bt_bridge 1.0"
#define DEVICE_NAME "Musikbox"

#define PIN_I2S_BCLK 26
#define PIN_I2S_WS 25
#define PIN_I2S_DIN 33
#define PIN_UART_RX 18
#define PIN_UART_TX 19
#define CTRL_UART UART_NUM_1
#define OUT_RATE 44100            // A2DP/SBC

#define RING_FRAMES 8192          // Stereo-Frames, ca. 186 ms bei 44,1 kHz (Zweierpotenz)

static const char* TAG = "bt_bridge";

// ---------------------------------------------------------------- Zustand
static i2s_chan_handle_t s_rx = NULL;
static volatile uint32_t s_in_rate = 44100;
static volatile uint32_t s_rate_req = 0;     // neue Abtastrate fuer den I2S-Task
static volatile bool s_streaming = false;     // A2DP-Medienstrom laeuft
static volatile bool s_flush = false;         // Ringpuffer beim naechsten Abholen leeren
static bool s_connected = false;
static bool s_scanning = false;
static esp_bd_addr_t s_peer;

// ---------------------------------------------------------------- UART-Ausgabe
static void send_line(const char* fmt, ...) {
    char buf[160];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf) - 1, fmt, ap);
    va_end(ap);
    if (n < 0) return;
    if (n > (int)sizeof(buf) - 2) n = sizeof(buf) - 2;
    buf[n++] = '\n';
    uart_write_bytes(CTRL_UART, buf, n);  // ein Aufruf pro Zeile: Zeilen mischen sich nicht
}

static void mac_to_str(const esp_bd_addr_t a, char* out) {
    sprintf(out, "%02x:%02x:%02x:%02x:%02x:%02x", a[0], a[1], a[2], a[3], a[4], a[5]);
}

static bool str_to_mac(const char* s, esp_bd_addr_t out) {
    unsigned v[6];
    if (strlen(s) != 17 || sscanf(s, "%2x:%2x:%2x:%2x:%2x:%2x", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) != 6) return false;
    for (int i = 0; i < 6; ++i) out[i] = (uint8_t)v[i];
    return true;
}

// ---------------------------------------------------------------- Ringpuffer (ein Schreiber, ein Leser)
static int16_t s_ring[RING_FRAMES * 2];
static volatile uint32_t s_head = 0;  // geschrieben (I2S-Task)
static volatile uint32_t s_tail = 0;  // gelesen (A2DP-Callback)

static uint32_t ring_fill(void) { return s_head - s_tail; }

static void ring_push(const int16_t* pcm, size_t frames) {
    for (size_t i = 0; i < frames; ++i) {
        if (ring_fill() >= RING_FRAMES) return;  // voll: Rest verwerfen (Drift wird beim Lesen ausgeglichen)
        uint32_t idx = s_head & (RING_FRAMES - 1);
        s_ring[idx * 2] = pcm[i * 2];
        s_ring[idx * 2 + 1] = pcm[i * 2 + 1];
        __atomic_store_n(&s_head, s_head + 1, __ATOMIC_RELEASE);
    }
}

static bool ring_pop(int16_t* lr) {
    if (__atomic_load_n(&s_head, __ATOMIC_ACQUIRE) == s_tail) return false;
    uint32_t idx = s_tail & (RING_FRAMES - 1);
    lr[0] = s_ring[idx * 2];
    lr[1] = s_ring[idx * 2 + 1];
    __atomic_store_n(&s_tail, s_tail + 1, __ATOMIC_RELEASE);
    return true;
}

// ---------------------------------------------------------------- A2DP-Daten: Ringpuffer -> 44,1 kHz
static int32_t a2d_data_cb(uint8_t* data, int32_t len) {
    static bool primed = false;
    static float phase = 1.0f;
    static int16_t prev[2], cur[2];
    if (data == NULL || len <= 0) return 0;
    int16_t* out = (int16_t*)data;
    int32_t frames = len / 4;

    if (s_flush) {
        s_flush = false;
        s_tail = __atomic_load_n(&s_head, __ATOMIC_ACQUIRE);
        primed = false;
    }
    uint32_t fill = ring_fill();
    if (!primed) {
        if (fill < RING_FRAMES / 4) {  // erst etwas Vorrat sammeln, sonst knackst es
            memset(data, 0, len);
            return len;
        }
        primed = true;
        phase = 1.0f;
    }
    // Abtastrate der Box umrechnen; kleine Korrektur gegen Uhrendrift zwischen S3 und Bluetooth
    float step = (float)s_in_rate / OUT_RATE;
    if (fill > RING_FRAMES * 3 / 4) step *= 1.003f;
    else if (fill < RING_FRAMES / 8) step *= 0.997f;

    for (int32_t i = 0; i < frames; ++i) {
        while (phase >= 1.0f) {
            int16_t next[2];
            if (!ring_pop(next)) {  // leer (Box pausiert): Rest still
                primed = false;
                memset(out + i * 2, 0, (frames - i) * 4);
                return len;
            }
            prev[0] = cur[0];
            prev[1] = cur[1];
            cur[0] = next[0];
            cur[1] = next[1];
            phase -= 1.0f;
        }
        out[i * 2] = (int16_t)(prev[0] + (cur[0] - prev[0]) * phase);
        out[i * 2 + 1] = (int16_t)(prev[1] + (cur[1] - prev[1]) * phase);
        phase += step;
    }
    return len;
}

// ---------------------------------------------------------------- I2S-Slave: Ton der Box mithoeren
static void i2s_task(void* arg) {
    static int16_t buf[256 * 2];
    while (true) {
        uint32_t req = s_rate_req;
        if (req) {
            s_rate_req = 0;
            i2s_channel_disable(s_rx);
            i2s_std_clk_config_t clk = I2S_STD_CLK_DEFAULT_CONFIG(req);
            if (i2s_channel_reconfig_std_clock(s_rx, &clk) == ESP_OK) s_in_rate = req;
            i2s_channel_enable(s_rx);
            s_flush = true;
            ESP_LOGI(TAG, "Eingang %lu Hz", (unsigned long)req);
        }
        size_t got = 0;
        i2s_channel_read(s_rx, buf, sizeof(buf), &got, pdMS_TO_TICKS(50));  // ohne Takt: Zeitablauf
        if (got >= 4 && s_streaming) ring_push(buf, got / 4);
    }
}

static esp_err_t i2s_init(void) {
    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_SLAVE);
    chan.dma_desc_num = 6;
    chan.dma_frame_num = 256;
    esp_err_t err = i2s_new_channel(&chan, NULL, &s_rx);
    if (err != ESP_OK) return err;
    i2s_std_config_t cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(44100),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = PIN_I2S_BCLK,
            .ws = PIN_I2S_WS,
            .dout = I2S_GPIO_UNUSED,
            .din = PIN_I2S_DIN,
            .invert_flags = {.mclk_inv = false, .bclk_inv = false, .ws_inv = false},
        },
    };
    err = i2s_channel_init_std_mode(s_rx, &cfg);
    if (err == ESP_OK) err = i2s_channel_enable(s_rx);
    return err;
}

// ---------------------------------------------------------------- GAP: Suche und Kopplung
static void report_device(esp_bt_gap_cb_param_t* param) {
    uint32_t cod = 0;
    int rssi = -127;
    char name[ESP_BT_GAP_MAX_BDNAME_LEN + 1] = "";
    uint8_t* eir = NULL;
    for (int i = 0; i < param->disc_res.num_prop; ++i) {
        esp_bt_gap_dev_prop_t* p = &param->disc_res.prop[i];
        switch (p->type) {
            case ESP_BT_GAP_DEV_PROP_COD: cod = *(uint32_t*)p->val; break;
            case ESP_BT_GAP_DEV_PROP_RSSI: rssi = *(int8_t*)p->val; break;
            case ESP_BT_GAP_DEV_PROP_BDNAME: {
                int n = p->len < ESP_BT_GAP_MAX_BDNAME_LEN ? p->len : ESP_BT_GAP_MAX_BDNAME_LEN;
                memcpy(name, p->val, n);
                name[n] = '\0';
                break;
            }
            case ESP_BT_GAP_DEV_PROP_EIR: eir = (uint8_t*)p->val; break;
            default: break;
        }
    }
    // Nur Audio-Geraete (Kopfhoerer, Lautsprecher) anbieten
    if (cod && esp_bt_gap_get_cod_major_dev(cod) != ESP_BT_COD_MAJOR_DEV_AV &&
        !(esp_bt_gap_get_cod_srvc(cod) & ESP_BT_COD_SRVC_RENDERING)) {
        return;
    }
    if (!name[0] && eir) {
        uint8_t len = 0;
        uint8_t* n = esp_bt_gap_resolve_eir_data(eir, ESP_BT_EIR_TYPE_CMPL_LOCAL_NAME, &len);
        if (!n) n = esp_bt_gap_resolve_eir_data(eir, ESP_BT_EIR_TYPE_SHORT_LOCAL_NAME, &len);
        if (n) {
            if (len > ESP_BT_GAP_MAX_BDNAME_LEN) len = ESP_BT_GAP_MAX_BDNAME_LEN;
            memcpy(name, n, len);
            name[len] = '\0';
        }
    }
    for (char* c = name; *c; ++c) {
        if ((unsigned char)*c < 0x20) *c = ' ';  // kein Zeilenumbruch im Protokoll
    }
    if (strlen(name) > 48) name[48] = '\0';
    char mac[18];
    mac_to_str(param->disc_res.bda, mac);
    send_line("FOUND %s %d %s", mac, rssi, name);
}

static void gap_cb(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t* param) {
    switch (event) {
        case ESP_BT_GAP_DISC_RES_EVT:
            report_device(param);
            break;
        case ESP_BT_GAP_DISC_STATE_CHANGED_EVT:
            if (param->disc_st_chg.state == ESP_BT_GAP_DISCOVERY_STOPPED && s_scanning) {
                s_scanning = false;
                send_line("SCAN_END");
            }
            break;
        case ESP_BT_GAP_AUTH_CMPL_EVT:
            if (param->auth_cmpl.stat == ESP_BT_STATUS_SUCCESS) {
                send_line("LOG Gekoppelt mit %s", (char*)param->auth_cmpl.device_name);
            } else {
                send_line("ERR Kopplung fehlgeschlagen (%d)", param->auth_cmpl.stat);
            }
            break;
        case ESP_BT_GAP_PIN_REQ_EVT: {  // aeltere Kopfhoerer: PIN 0000
            esp_bt_pin_code_t pin;
            int len = param->pin_req.min_16_digit ? 16 : 4;
            memset(pin, '0', sizeof(pin));
            esp_bt_gap_pin_reply(param->pin_req.bda, true, len, pin);
            break;
        }
        case ESP_BT_GAP_CFM_REQ_EVT:  // Secure Simple Pairing ohne Anzeige: bestaetigen
            esp_bt_gap_ssp_confirm_reply(param->cfm_req.bda, true);
            break;
        default:
            break;
    }
}

// ---------------------------------------------------------------- A2DP und AVRCP
static void a2d_cb(esp_a2d_cb_event_t event, esp_a2d_cb_param_t* param) {
    char mac[18];
    switch (event) {
        case ESP_A2D_CONNECTION_STATE_EVT:
            mac_to_str(param->conn_stat.remote_bda, mac);
            if (param->conn_stat.state == ESP_A2D_CONNECTION_STATE_CONNECTED) {
                memcpy(s_peer, param->conn_stat.remote_bda, sizeof(esp_bd_addr_t));
                s_connected = true;
                send_line("STATE connected %s", mac);
                esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY);
            } else if (param->conn_stat.state == ESP_A2D_CONNECTION_STATE_DISCONNECTED) {
                s_connected = false;
                s_streaming = false;
                send_line("STATE disconnected %s", mac);
            }
            break;
        case ESP_A2D_MEDIA_CTRL_ACK_EVT:
            if (param->media_ctrl_stat.status != ESP_A2D_MEDIA_CTRL_ACK_SUCCESS) {
                send_line("ERR Medienstrom: Befehl %d abgelehnt", param->media_ctrl_stat.cmd);
            } else if (param->media_ctrl_stat.cmd == ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY) {
                esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_START);
            }
            break;
        case ESP_A2D_AUDIO_STATE_EVT:
            s_streaming = param->audio_stat.state == ESP_A2D_AUDIO_STATE_STARTED;
            if (s_streaming) s_flush = true;
            send_line("LOG Medienstrom %s", s_streaming ? "laeuft" : "angehalten");
            break;
        default:
            break;
    }
}

static void avrc_ct_cb(esp_avrc_ct_cb_event_t event, esp_avrc_ct_cb_param_t* param) {
    (void)event;
    (void)param;
}

static void avrc_tg_cb(esp_avrc_tg_cb_event_t event, esp_avrc_tg_cb_param_t* param) {
    if (event != ESP_AVRC_TG_PASSTHROUGH_CMD_EVT || param->psth_cmd.key_state != ESP_AVRC_PT_CMD_STATE_PRESSED) return;
    const char* key = NULL;
    switch (param->psth_cmd.key_code) {
        case ESP_AVRC_PT_CMD_PLAY: key = "play"; break;
        case ESP_AVRC_PT_CMD_PAUSE: key = "pause"; break;
        case ESP_AVRC_PT_CMD_STOP: key = "stop"; break;
        case ESP_AVRC_PT_CMD_FORWARD: key = "next"; break;
        case ESP_AVRC_PT_CMD_BACKWARD: key = "prev"; break;
        case ESP_AVRC_PT_CMD_VOL_UP: key = "volup"; break;
        case ESP_AVRC_PT_CMD_VOL_DOWN: key = "voldown"; break;
        default: break;
    }
    if (key) send_line("KEY %s", key);
}

static void bt_init(void) {
    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_BLE));
    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_bt_controller_init(&bt_cfg));
    ESP_ERROR_CHECK(esp_bt_controller_enable(ESP_BT_MODE_CLASSIC_BT));
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 2, 0)
    esp_bluedroid_config_t bd_cfg = BT_BLUEDROID_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_bluedroid_init_with_cfg(&bd_cfg));
#else
    ESP_ERROR_CHECK(esp_bluedroid_init());
#endif
    ESP_ERROR_CHECK(esp_bluedroid_enable());

#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 2, 0)
    esp_bt_gap_set_device_name(DEVICE_NAME);
#else
    esp_bt_dev_set_device_name(DEVICE_NAME);
#endif
    esp_bt_gap_register_callback(gap_cb);
    esp_bt_io_cap_t iocap = ESP_BT_IO_CAP_NONE;
    esp_bt_gap_set_security_param(ESP_BT_SP_IOCAP_MODE, &iocap, sizeof(uint8_t));
    esp_bt_pin_code_t pin = {0};
    esp_bt_gap_set_pin(ESP_BT_PIN_TYPE_VARIABLE, 0, pin);

    // AVRCP: Ziel fuer die Tasten am Kopfhoerer
    ESP_ERROR_CHECK(esp_avrc_ct_init());
    esp_avrc_ct_register_callback(avrc_ct_cb);
    ESP_ERROR_CHECK(esp_avrc_tg_init());
    esp_avrc_tg_register_callback(avrc_tg_cb);
    esp_avrc_psth_bit_mask_t cmds = {0};
    const uint8_t keys[] = {ESP_AVRC_PT_CMD_PLAY, ESP_AVRC_PT_CMD_PAUSE, ESP_AVRC_PT_CMD_STOP, ESP_AVRC_PT_CMD_FORWARD,
                            ESP_AVRC_PT_CMD_BACKWARD, ESP_AVRC_PT_CMD_VOL_UP, ESP_AVRC_PT_CMD_VOL_DOWN};
    for (size_t i = 0; i < sizeof(keys); ++i) esp_avrc_psth_bit_mask_operation(ESP_AVRC_BIT_MASK_OP_SET, &cmds, keys[i]);
    esp_avrc_tg_set_psth_cmd_filter(ESP_AVRC_PSTH_FILTER_SUPPORTED_CMD, &cmds);

    esp_a2d_register_callback(a2d_cb);
    ESP_ERROR_CHECK(esp_a2d_source_init());
    esp_a2d_source_register_data_callback(a2d_data_cb);

    // Die Box ist Quelle: fuer andere Geraete weder sichtbar noch verbindbar
    esp_bt_gap_set_scan_mode(ESP_BT_NON_CONNECTABLE, ESP_BT_NON_DISCOVERABLE);
}

// ---------------------------------------------------------------- Befehle vom S3
static void handle_command(char* line) {
    char* arg = strchr(line, ' ');
    if (arg) *arg++ = '\0';
    esp_bd_addr_t bda;
    if (strcmp(line, "HELLO") == 0) {
        send_line("READY %s", VERSION);
    } else if (strcmp(line, "SCAN") == 0) {
        if (!s_scanning) {
            s_scanning = true;
            // 12 x 1,28 s = ca. 15 s
            if (esp_bt_gap_start_discovery(ESP_BT_INQ_MODE_GENERAL_INQUIRY, 12, 0) != ESP_OK) {
                s_scanning = false;
                send_line("ERR Suche nicht moeglich");
                send_line("SCAN_END");
            }
        }
    } else if (strcmp(line, "CONNECT") == 0 && arg && str_to_mac(arg, bda)) {
        if (s_scanning) esp_bt_gap_cancel_discovery();
        if (s_connected && memcmp(bda, s_peer, sizeof(bda)) == 0) {
            send_line("STATE connected %s", arg);
        } else if (esp_a2d_source_connect(bda) == ESP_OK) {
            send_line("STATE connecting %s", arg);
        } else {
            send_line("ERR Verbinden nicht moeglich");
            send_line("STATE disconnected %s", arg);
        }
    } else if (strcmp(line, "DISCONNECT") == 0) {
        if (s_connected) {
            esp_a2d_source_disconnect(s_peer);  // meldet sich mit STATE disconnected
        } else {
            send_line("STATE idle");
        }
    } else if (strcmp(line, "FORGET") == 0 && arg && str_to_mac(arg, bda)) {
        esp_bt_gap_remove_bond_device(bda);
        send_line("LOG Kopplung %s geloescht", arg);
    } else if (strcmp(line, "RATE") == 0 && arg) {
        unsigned long hz = strtoul(arg, NULL, 10);
        if (hz >= 8000 && hz <= 48000 && hz != s_in_rate) s_rate_req = (uint32_t)hz;
    } else {
        send_line("ERR unbekannter Befehl: %s", line);
    }
}

static void uart_task(void* arg) {
    char line[96];
    size_t n = 0;
    uint8_t buf[64];
    while (true) {
        int got = uart_read_bytes(CTRL_UART, buf, sizeof(buf), pdMS_TO_TICKS(200));
        for (int i = 0; i < got; ++i) {
            char c = (char)buf[i];
            if (c == '\n' || c == '\r') {
                if (n) {
                    line[n] = '\0';
                    handle_command(line);
                    n = 0;
                }
            } else if (n < sizeof(line) - 1) {
                line[n++] = c;
            }
        }
    }
}

void app_main(void) {
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    uart_config_t ucfg = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_ERROR_CHECK(uart_driver_install(CTRL_UART, 512, 1024, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(CTRL_UART, &ucfg));
    ESP_ERROR_CHECK(uart_set_pin(CTRL_UART, PIN_UART_TX, PIN_UART_RX, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));

    ESP_ERROR_CHECK(i2s_init());
    bt_init();

    xTaskCreatePinnedToCore(i2s_task, "i2s_rx", 3072, NULL, 10, NULL, 1);
    xTaskCreatePinnedToCore(uart_task, "ctrl", 4096, NULL, 5, NULL, 0);
    ESP_LOGI(TAG, "%s bereit", VERSION);
    send_line("READY %s", VERSION);
}

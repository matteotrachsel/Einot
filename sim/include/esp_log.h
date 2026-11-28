#pragma once
// PC-Simulation: Logausgabe auf die Konsole (und ins Bedienpanel)
#ifdef __cplusplus
extern "C" {
#endif
void sim_log(char level, const char* tag, const char* fmt, ...) __attribute__((format(printf, 3, 4)));
#ifdef __cplusplus
}
#endif
#define ESP_LOGE(tag, ...) sim_log('E', tag, __VA_ARGS__)
#define ESP_LOGW(tag, ...) sim_log('W', tag, __VA_ARGS__)
#define ESP_LOGI(tag, ...) sim_log('I', tag, __VA_ARGS__)
#define ESP_LOGD(tag, ...) do { (void)(tag); } while (0)

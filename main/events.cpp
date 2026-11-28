#include "events.h"

#include <cstring>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

namespace events {
namespace {
QueueHandle_t s_queue = nullptr;
}

bool init() {
    if (!s_queue) s_queue = xQueueCreate(32, sizeof(Event));
    return s_queue != nullptr;
}

bool post(const Event& ev) {
    if (!s_queue) return false;
    return xQueueSend(s_queue, &ev, pdMS_TO_TICKS(50)) == pdTRUE;
}

bool post(EvType type, int32_t value, const char* uid) {
    Event ev;
    ev.type = type;
    ev.value = value;
    if (uid) {
        strncpy(ev.uid, uid, sizeof(ev.uid) - 1);
        ev.uid[sizeof(ev.uid) - 1] = '\0';
    }
    return post(ev);
}

bool receive(Event& ev, uint32_t timeout_ms) {
    if (!s_queue) return false;
    return xQueueReceive(s_queue, &ev, pdMS_TO_TICKS(timeout_ms)) == pdTRUE;
}
}  // namespace events

// Nachbildung von FreeRTOS, esp_timer, Zufall, Schlaf und Neustart mit Standard-C++-Threads.
// 1 Tick = 1 ms (wie CONFIG_FREERTOS_HZ=1000 in der Firmware).
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <mutex>
#include <random>
#include <thread>
#include <vector>

#include "esp_random.h"
#include "esp_rom_sys.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "sim.h"

namespace {
using Clock = std::chrono::steady_clock;
const auto s_boot = Clock::now();

// Wartet auf eine Bedingung; portMAX_DELAY = unbegrenzt. Im simulierten Tiefschlaf frieren alle Tasks ein.
template <typename Pred>
bool wait_for(std::condition_variable& cv, std::unique_lock<std::mutex>& lock, TickType_t ticks, Pred pred) {
    if (ticks == portMAX_DELAY) {
        while (!pred()) {
            cv.wait_for(lock, std::chrono::milliseconds(200));
            lock.unlock();
            sim::freeze_if_sleeping();
            lock.lock();
        }
        return true;
    }
    return cv.wait_for(lock, std::chrono::milliseconds(ticks), pred);
}

struct Queue {
    std::mutex m;
    std::condition_variable cv;
    std::deque<std::vector<uint8_t>> items;
    size_t item_size;
    size_t capacity;
};

struct EventGroup {
    std::mutex m;
    std::condition_variable cv;
    EventBits_t bits = 0;
};
}  // namespace

// ---------------------------------------------------------------- Tasks
BaseType_t xTaskCreatePinnedToCore(TaskFunction_t fn, const char*, uint32_t, void* arg, UBaseType_t, TaskHandle_t* handle, BaseType_t) {
    std::thread([fn, arg] { fn(arg); }).detach();
    if (handle) *handle = nullptr;
    return pdPASS;
}

BaseType_t xTaskCreate(TaskFunction_t fn, const char* name, uint32_t stack, void* arg, UBaseType_t prio, TaskHandle_t* handle) {
    return xTaskCreatePinnedToCore(fn, name, stack, arg, prio, handle, 0);
}

void vTaskDelete(TaskHandle_t) {}  // Task-Funktion kehrt danach zurueck, der Thread endet

void vTaskDelay(TickType_t ticks) {
    sim::freeze_if_sleeping();
    std::this_thread::sleep_for(std::chrono::milliseconds(ticks == 0 ? 1 : ticks));
    sim::freeze_if_sleeping();
}

// ---------------------------------------------------------------- Queues
QueueHandle_t xQueueCreate(UBaseType_t length, UBaseType_t item_size) {
    auto* q = new Queue;
    q->item_size = item_size;
    q->capacity = length;
    return q;
}

BaseType_t xQueueSend(QueueHandle_t h, const void* item, TickType_t ticks) {
    auto* q = static_cast<Queue*>(h);
    std::unique_lock<std::mutex> lock(q->m);
    if (!wait_for(q->cv, lock, ticks, [q] { return q->items.size() < q->capacity; })) return pdFALSE;
    const auto* p = static_cast<const uint8_t*>(item);
    q->items.emplace_back(p, p + q->item_size);
    q->cv.notify_all();
    return pdTRUE;
}

BaseType_t xQueueReceive(QueueHandle_t h, void* item, TickType_t ticks) {
    auto* q = static_cast<Queue*>(h);
    std::unique_lock<std::mutex> lock(q->m);
    if (!wait_for(q->cv, lock, ticks, [q] { return !q->items.empty(); })) return pdFALSE;
    memcpy(item, q->items.front().data(), q->item_size);
    q->items.pop_front();
    q->cv.notify_all();
    lock.unlock();
    sim::freeze_if_sleeping();
    return pdTRUE;
}

// ---------------------------------------------------------------- Event Groups
EventGroupHandle_t xEventGroupCreate() { return new EventGroup; }

EventBits_t xEventGroupGetBits(EventGroupHandle_t h) {
    auto* g = static_cast<EventGroup*>(h);
    std::lock_guard<std::mutex> lock(g->m);
    return g->bits;
}

EventBits_t xEventGroupSetBits(EventGroupHandle_t h, EventBits_t bits) {
    auto* g = static_cast<EventGroup*>(h);
    std::lock_guard<std::mutex> lock(g->m);
    g->bits |= bits;
    g->cv.notify_all();
    return g->bits;
}

EventBits_t xEventGroupClearBits(EventGroupHandle_t h, EventBits_t bits) {
    auto* g = static_cast<EventGroup*>(h);
    std::lock_guard<std::mutex> lock(g->m);
    EventBits_t old = g->bits;
    g->bits &= ~bits;
    return old;
}

EventBits_t xEventGroupWaitBits(EventGroupHandle_t h, EventBits_t bits, BaseType_t clear, BaseType_t all, TickType_t ticks) {
    auto* g = static_cast<EventGroup*>(h);
    std::unique_lock<std::mutex> lock(g->m);
    auto ok = [&] { return all ? (g->bits & bits) == bits : (g->bits & bits) != 0; };
    wait_for(g->cv, lock, ticks, ok);
    EventBits_t result = g->bits;
    if (clear && ok()) g->bits &= ~bits;
    return result;
}

// ---------------------------------------------------------------- esp_timer
int64_t esp_timer_get_time() {
    return std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - s_boot).count();
}

namespace {
struct SimTimer {
    esp_timer_cb_t cb;
    void* arg;
    std::atomic<uint64_t> generation{0};
};
}  // namespace

esp_err_t esp_timer_create(const esp_timer_create_args_t* args, esp_timer_handle_t* out) {
    auto* t = new SimTimer;
    t->cb = args->callback;
    t->arg = args->arg;
    *out = t;
    return ESP_OK;
}

esp_err_t esp_timer_start_once(esp_timer_handle_t h, uint64_t us) {
    auto* t = static_cast<SimTimer*>(h);
    uint64_t gen = ++t->generation;
    std::thread([t, us, gen] {
        std::this_thread::sleep_for(std::chrono::microseconds(us));
        sim::freeze_if_sleeping();
        if (t->generation == gen) t->cb(t->arg);
    }).detach();
    return ESP_OK;
}

esp_err_t esp_timer_stop(esp_timer_handle_t h) {
    ++static_cast<SimTimer*>(h)->generation;
    return ESP_OK;
}

// ---------------------------------------------------------------- Zufall, Verzoegerung
uint32_t esp_random() {
    static std::mutex m;
    static std::mt19937 rng{std::random_device{}()};
    std::lock_guard<std::mutex> lock(m);
    return rng();
}

void esp_fill_random(void* buf, size_t len) {
    auto* p = static_cast<uint8_t*>(buf);
    for (size_t i = 0; i < len; ++i) p[i] = static_cast<uint8_t>(esp_random());
}

void esp_rom_delay_us(uint32_t us) { std::this_thread::sleep_for(std::chrono::microseconds(us)); }

// ---------------------------------------------------------------- Schlaf und Neustart
esp_sleep_wakeup_cause_t esp_sleep_get_wakeup_cause() {
    switch (sim::wake_cause()) {
        case sim::Wake::Button: return ESP_SLEEP_WAKEUP_EXT1;
        case sim::Wake::Timer: return ESP_SLEEP_WAKEUP_TIMER;
        default: return ESP_SLEEP_WAKEUP_UNDEFINED;
    }
}

esp_err_t esp_sleep_enable_ext1_wakeup(uint64_t, esp_sleep_ext1_wakeup_mode_t) {
    sim::configure_ext1_wakeup(true);
    return ESP_OK;
}

esp_err_t esp_sleep_enable_timer_wakeup(uint64_t us) {
    sim::configure_timer_wakeup(us);
    return ESP_OK;
}

esp_err_t esp_sleep_pd_config(esp_sleep_pd_domain_t, esp_sleep_pd_option_t) { return ESP_OK; }

void esp_deep_sleep_start() { sim::enter_deep_sleep(); }

void esp_restart() { sim::restart_process(sim::Wake::None); }

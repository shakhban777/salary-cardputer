#pragma once
#include <cstdint>

// Run scheduled work only when the test advances the simulated radio.
constexpr int pdPASS = 1;
inline void (*scheduled)(void*) = nullptr;
inline int xTaskCreate(void (*fn)(void*), const char*, int, void*, int, void*) {
    scheduled = fn;
    return pdPASS;
}
inline void vTaskDelete(void*) {}

using TaskHandle_t = void*;
inline bool notified = false;
constexpr bool pdTRUE = true;
inline unsigned pdMS_TO_TICKS(unsigned ms) { return ms; }
inline void* xTaskGetCurrentTaskHandle() { return &notified; }
inline void xTaskNotifyGive(void* task) { *static_cast<bool*>(task) = true; }
inline bool ulTaskNotifyTake(bool, unsigned) {
    bool result = notified;
    notified = false;
    return result;
}

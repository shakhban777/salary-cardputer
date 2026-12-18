#pragma once
#include <cstdint>
using esp_event_base_t = const char*;
using esp_event_handler_instance_t = void*;
using EventHandler = void (*)(void*, esp_event_base_t, int32_t, void*);
constexpr int ESP_ERR_INVALID_STATE = 259, WIFI_EVENT_STA_START = 2;
constexpr auto WIFI_EVENT = "wifi";
inline EventHandler stationHandler = nullptr;
inline void* stationArg = nullptr;
inline int esp_event_loop_create_default() { return ESP_ERR_INVALID_STATE; }
inline int esp_event_handler_instance_register(esp_event_base_t, int, EventHandler cb, void* arg,
                                               esp_event_handler_instance_t* instance) {
    stationHandler = cb;
    stationArg = arg;
    *instance = &stationHandler;
    return 0;
}
inline int esp_event_handler_instance_unregister(esp_event_base_t, int, esp_event_handler_instance_t) {
    stationHandler = nullptr;
    return 0;
}

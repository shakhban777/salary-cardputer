#pragma once
#include <cstdint>

using esp_err_t = int;
constexpr int ESP_OK = 0, ESP_FAIL = -1, ESP_ERR_NO_MEM = 257;
struct wifi_ap_record_t { uint8_t ssid[33]; };
constexpr int ESP_ERR_WIFI_TIMEOUT = 0x300c;
enum wifi_scan_type_t { WIFI_SCAN_TYPE_ACTIVE, WIFI_SCAN_TYPE_PASSIVE };
struct wifi_scan_config_t {
    uint8_t channel;
    bool show_hidden;
    wifi_scan_type_t scan_type;
    struct {
        struct { unsigned min, max; } active;
        unsigned passive;
    } scan_time;
};
int esp_wifi_scan_start(const wifi_scan_config_t*, bool block);
int esp_wifi_scan_stop();
int esp_wifi_scan_get_ap_num(uint16_t* count);
int esp_wifi_scan_get_ap_records(uint16_t* count, wifi_ap_record_t* records);
int esp_wifi_clear_ap_list();

#include <esp_event.h>
struct wifi_country_t { uint8_t schan, nchan; };
struct wifi_init_config_t { bool nvs_enable; };
#define WIFI_INIT_CONFIG_DEFAULT() {true}
constexpr int WIFI_STORAGE_RAM = 1, WIFI_MODE_STA = 1, WIFI_PS_NONE = 0;
inline bool initialized = false, started = false, notifyStart = true;
inline int esp_wifi_init(wifi_init_config_t* init) {
    if (initialized || init->nvs_enable) return ESP_FAIL;
    initialized = true;
    return ESP_OK;
}
inline int esp_wifi_set_storage(int value) { return value == WIFI_STORAGE_RAM ? ESP_OK : ESP_FAIL; }
inline int esp_wifi_set_mode(int value) { return value == WIFI_MODE_STA ? ESP_OK : ESP_FAIL; }
inline int esp_wifi_set_ps(int value) { return value == WIFI_PS_NONE ? ESP_OK : ESP_FAIL; }
inline int esp_wifi_start() {
    if (!initialized || !stationHandler) return ESP_FAIL;
    started = true;
    if (notifyStart) stationHandler(stationArg, WIFI_EVENT, WIFI_EVENT_STA_START, nullptr);
    return ESP_OK;
}
inline int esp_wifi_get_country(wifi_country_t* country) { *country = {1, 11}; return ESP_OK; }
inline int esp_wifi_stop() { started = false; return ESP_OK; }
inline int esp_wifi_deinit() { initialized = false; return ESP_OK; }

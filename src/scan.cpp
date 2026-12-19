#include "scan.h"
#include <Arduino.h>
#include <WiFi.h>
#include <esp_event.h>
#include <esp_netif.h>
#include <esp_wifi.h>
#include <atomic>
#include <memory>

namespace {
WifiList pending;
std::atomic<bool> ready{false};

void addRecord(wifi_ap_record_t& record) {
    record.ssid[32] = 0;
    pending.add(reinterpret_cast<const char*>(record.ssid));
}

esp_err_t readArduinoScan() {
    if (!WiFi.waitStatusBits(WIFI_SCAN_DONE_BIT, 10000)) {
        esp_wifi_scan_stop();
        return ESP_ERR_WIFI_TIMEOUT;
    }
    int count = WiFi.scanComplete();
    if (count > 0) pending.records += count;
    for (int i = 0; i < count && i < 256 && pending.count < WifiList::capacity; ++i) {
        auto* record = static_cast<wifi_ap_record_t*>(WiFi.getScanInfoByIndex(i));
        if (record) addRecord(*record);
    }
    WiFi.scanDelete();
    return count < 0 ? ESP_FAIL : ESP_OK;
}

esp_err_t scanChannel(uint8_t channel, bool arduinoEvents) {
    wifi_scan_config_t config{};
    config.show_hidden = true;
    config.channel = channel;
    if (channel) {
        config.scan_type = WIFI_SCAN_TYPE_PASSIVE;
        config.scan_time.passive = 250;
    } else {
        config.scan_type = WIFI_SCAN_TYPE_ACTIVE;
        config.scan_time.active.min = 100;
        config.scan_time.active.max = 300;
    }
    // Arduino consumes the driver's AP list on SCAN_DONE. Request that event
    // explicitly when its handler is installed, and read the list only once.
    if (arduinoEvents) WiFi.scanDelete();
    esp_err_t err = esp_wifi_scan_start(&config, !arduinoEvents);
    if (err != ESP_OK) return err;

    if (channel) ++pending.channels;
    if (arduinoEvents) return readArduinoScan();

    uint16_t count = 0;
    err = esp_wifi_scan_get_ap_num(&count);
    if (err != ESP_OK || !count) return err;

    // Keep up to 256 candidates for the 32 unique names shown on screen.
    if (count > 256) count = 256;
    std::unique_ptr<wifi_ap_record_t[]> records(new (std::nothrow) wifi_ap_record_t[count]);
    if (!records) return ESP_ERR_NO_MEM;
    err = esp_wifi_scan_get_ap_records(&count, records.get());
    if (err != ESP_OK) return err;
    pending.records += count;
    for (int i = 0; i < count && pending.count < WifiList::capacity; ++i) {
        addRecord(records[i]);
    }
    return ESP_OK;
}

esp_err_t search() {
    // WiFi.mode() during sync installs persistent Arduino event handlers.
    // Before the first sync there is no event group and this returns immediately.
    const bool arduinoEvents = WiFi.waitStatusBits(STA_STARTED_BIT, 3000);
    esp_err_t err = scanChannel(0, arduinoEvents);
    if (err != ESP_OK || pending.count) return err;

    // Read each channel separately when the all-channel result was empty.
    wifi_country_t country{};
    err = esp_wifi_get_country(&country);
    if (err != ESP_OK) return err;
    for (int ch = country.schan; ch < country.schan + country.nchan; ++ch) {
        err = scanChannel(ch, arduinoEvents);
        if (err != ESP_OK || pending.count == WifiList::capacity) break;
    }
    return err;
}

void stationStarted(void* task, esp_event_base_t, int32_t, void*) {
    xTaskNotifyGive(static_cast<TaskHandle_t>(task));
}

esp_err_t scan() {
    esp_err_t err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return err;
    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return err;

    // Like Launcher, disable NVS before driver initialization. Choosing RAM
    // storage after WiFi.mode() is too late to prevent loading shared settings.
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    init.nvs_enable = false;
    err = esp_wifi_init(&init);
    if (err != ESP_OK) return err;

    esp_event_handler_instance_t handler = nullptr;
    err = esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_STA_START, stationStarted,
                                              xTaskGetCurrentTaskHandle(), &handler);
    if (err == ESP_OK) err = esp_wifi_set_storage(WIFI_STORAGE_RAM);
    if (err == ESP_OK) err = esp_wifi_set_mode(WIFI_MODE_STA);
    if (err == ESP_OK) err = esp_wifi_set_ps(WIFI_PS_NONE);
    if (err == ESP_OK) err = esp_wifi_start();
    if (err == ESP_OK) {
        err = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(3000)) ? search() : ESP_ERR_WIFI_TIMEOUT;
        if (err != ESP_OK) esp_wifi_clear_ap_list();
        esp_wifi_stop();
    }
    if (handler) esp_event_handler_instance_unregister(WIFI_EVENT, WIFI_EVENT_STA_START, handler);
    esp_wifi_deinit();
    return err;
}

void scanWorker(void*) {
    pending.count = pending.channels = pending.records = 0;
    pending.error = scan();
    ready = true;
    vTaskDelete(nullptr);
}
}

bool beginScan() {
    return xTaskCreate(scanWorker, "scan", 6144, nullptr, 1, nullptr) == pdPASS;
}

bool pollScan(WifiList& list) {
    if (!ready.exchange(false)) return false;
    list = pending;
    return true;
}

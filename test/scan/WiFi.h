#pragma once
#include <esp_wifi.h>
#include <vector>

constexpr int STA_STARTED_BIT = 1, WIFI_SCAN_DONE_BIT = 2;

// Arduino keeps its event handler after WiFi.mode(WIFI_OFF). Like _scanDone
// in Arduino-ESP32 2.x, it consumes the driver's one-shot result list.
struct ArduinoWifi {
    bool listening = false, done = false, pending = false, deliver = true;
    std::vector<wifi_ap_record_t> records;

    void scanDone() {
        pending = false;
        uint16_t count = 0;
        esp_wifi_scan_get_ap_num(&count);
        records.resize(count);
        if (count && esp_wifi_scan_get_ap_records(&count, records.data()) != ESP_OK) records.clear();
        done = true;
    }
    int waitStatusBits(int bits, unsigned) {
        if (!listening) return 0;
        if (bits == WIFI_SCAN_DONE_BIT && pending && deliver) scanDone();
        return bits & ((started ? STA_STARTED_BIT : 0) | (done ? WIFI_SCAN_DONE_BIT : 0));
    }
    int scanComplete() { return done ? static_cast<int>(records.size()) : -2; }
    void* getScanInfoByIndex(int i) { return &records.at(i); }
    void scanDelete() {
        done = false;
        records.clear();
    }
};
inline ArduinoWifi WiFi;

#include <Arduino.h>
#include "scan.h"
#include <esp_wifi.h>
#include <WiFi.h>
#include <cassert>
#include <cstring>
#include <vector>

std::vector<const char*> visible;
int scanError = 0, readError = 0;

bool passiveOnly = false, found = false;
int onlyChannel = 0;
int esp_wifi_scan_start(const wifi_scan_config_t* config, bool block) {
    assert(started && config->channel <= 11);
    bool passive = config && config->scan_type == WIFI_SCAN_TYPE_PASSIVE;
    found = passive || !passiveOnly;
    if (onlyChannel) found = found && config->channel == onlyChannel;
    if (scanError) return scanError;
    if (WiFi.listening) {
        WiFi.pending = true;
        if (block) WiFi.scanDone();
    }
    return block || WiFi.listening ? ESP_OK : ESP_FAIL;
}
int esp_wifi_scan_get_ap_num(uint16_t* count) {
    *count = found ? visible.size() : 0;
    return ESP_OK;
}
int esp_wifi_scan_get_ap_records(uint16_t* count, wifi_ap_record_t* records) {
    if (readError) return readError;
    for (int i = 0; i < *count; ++i) {
        std::memcpy(records[i].ssid, visible[i], std::strlen(visible[i]) + 1);
    }
    found = false;
    return ESP_OK;
}
int esp_wifi_scan_stop() {
    WiFi.pending = false;
    return ESP_OK;
}
int esp_wifi_clear_ap_list() {
    assert(!WiFi.pending);
    found = false;
    return ESP_OK;
}

void runScan(WifiList& result) {
    assert(beginScan());
    assert(!pollScan(result));
    assert(scheduled);
    scheduled(nullptr);
    scheduled = nullptr;
    assert(pollScan(result));
    assert(!initialized && !started && !stationHandler);
    assert(!pollScan(result));
}

int main() {
    WifiList list;
    for (int i = 0; i < 50; ++i) {
        runScan(list);
        assert(!list.error && list.count == 0);
    }
    assert(list.channels == 11 && list.records == 0);
    notifyStart = false;
    runScan(list);
    assert(list.error == ESP_ERR_WIFI_TIMEOUT && list.channels == 0);
    notifyStart = true;
    visible.assign(35, "Home");
    visible.push_back("");
    visible.push_back("Office");
    runScan(list);
    assert(!list.error && list.count == 2);
    assert(!std::strcmp(list.names[0], "Home") && !std::strcmp(list.names[1], "Office"));

    passiveOnly = true;
    visible = {"Guest"};
    runScan(list);
    assert(!list.error && list.count == 1 && !std::strcmp(list.names[0], "Guest"));
    onlyChannel = 11;
    visible = {"Home", "Office", "Office", ""};
    runScan(list);
    assert(list.count == 2 && !std::strcmp(list.names[0], "Home"));
    assert(list.channels == 11 && list.records == 4);
    visible = {""};
    runScan(list);
    assert(!list.count && list.records == 1);
    onlyChannel = 0;
    passiveOnly = false;

    readError = ESP_ERR_NO_MEM;
    runScan(list);
    assert(list.error == readError && !list.count);
    readError = 0;
    scanError = ESP_FAIL;
    runScan(list);
    assert(list.error == scanError && !list.count);
    scanError = 0;
    visible.clear();
    runScan(list);
    assert(!list.error && !list.count);

    // W before connecting, then W and R after sync installed the Arduino handler.
    visible = {"Home"};
    runScan(list);
    assert(list.count == 1 && !std::strcmp(list.names[0], "Home"));
    WiFi.listening = true;
    visible = {"Office", "", "Office"};
    runScan(list);
    assert(!list.error && list.count == 1 && !std::strcmp(list.names[0], "Office"));
    assert(list.records == 3 && list.channels == 0);
    visible = {"Guest"};
    runScan(list);
    assert(!list.error && list.count == 1 && !std::strcmp(list.names[0], "Guest"));
    assert(WiFi.records.empty());

    // A lost completion must not look like an empty list or spoil the next search.
    WiFi.deliver = false;
    runScan(list);
    assert(list.error == ESP_ERR_WIFI_TIMEOUT && !list.count);
    WiFi.deliver = true;
    passiveOnly = true;
    onlyChannel = 11;
    visible = {"Cafe"};
    runScan(list);
    assert(!list.error && list.channels == 11 && list.records == 1);
    assert(list.count == 1 && !std::strcmp(list.names[0], "Cafe"));
    visible.clear();
    runScan(list);
    assert(!list.error && !list.records && !list.count);
}

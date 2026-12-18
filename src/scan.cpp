#include "scan.h"
#include <WiFi.h>

bool beginScan() {
    WiFi.persistent(false);
    if (WiFi.scanNetworks(true) == WIFI_SCAN_RUNNING) return true;
    WiFi.mode(WIFI_OFF);
    return false;
}

bool pollScan(WifiList& list) {
    int count = WiFi.scanComplete();
    if (count == WIFI_SCAN_RUNNING) return false;
    list.failed = count < 0;
    for (int i = 0; i < count && i < 256 && list.count < WifiList::capacity; ++i) {
        list.add(WiFi.SSID(i));
    }
    WiFi.scanDelete();
    WiFi.mode(WIFI_OFF);
    return true;
}

#pragma once
#include <cstring>

struct WifiList {
    static constexpr int capacity = 32;
    // A Wi-Fi SSID is at most 32 bytes. Repeated scans can copy all slots safely.
    char names[capacity][33] = {};
    int count = 0;
    int error = 0;
    int channels = 0;
    int records = 0;

    void add(const char* name) {
        size_t length = strnlen(name, sizeof(names[0]));
        if (!length || length > 32 || count == capacity) return;
        for (int i = 0; i < count; ++i) {
            if (!std::strcmp(names[i], name)) return;
        }
        std::memcpy(names[count++], name, length + 1);
    }
};

bool beginScan();
bool pollScan(WifiList& list);

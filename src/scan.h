#pragma once
#include <Arduino.h>

struct WifiList {
    static constexpr int capacity = 32;
    String names[capacity];
    int count = 0;
    bool failed = false;

    void add(const String& name) {
        if (name.isEmpty() || name.length() > 32 || count == capacity) return;
        for (int i = 0; i < count; ++i) {
            if (names[i] == name) return;
        }
        names[count++] = name;
    }
};

bool beginScan();
bool pollScan(WifiList& list);

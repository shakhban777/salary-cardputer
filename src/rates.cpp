#include "rates.h"
#include <ArduinoJson.h>
#include <cstdio>
#include <cstring>

namespace kopeika {
bool parseRates(const char* json, int last, History& out) {
    JsonDocument document;
    if (deserializeJson(document, json) || !document.is<JsonArray>() || document.size() != count) {
        return false;
    }

    History candidate;
    candidate.last = last;
    int month = last - count + 1;
    for (JsonObjectConst point : document.as<JsonArrayConst>()) {
        char expected[16];
        std::snprintf(expected, sizeof(expected), "%04d-%02d-01", month / 12, month % 12 + 1);
        if (!point["date"].is<const char*>() || std::strcmp(point["date"], expected) ||
            !point["rate"].is<double>()) return false;
        candidate.rates[month - last + count - 1] = point["rate"].as<double>();
        ++month;
    }
    if (!candidate.valid()) return false;
    out = candidate;
    return true;
}
}

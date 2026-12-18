#include "rates.h"
#include <ArduinoJson.h>
#include <cstdio>
#include <cstring>

namespace salary {
// HTTP Date is GMT. Normalize the calendar in the fixed-offset zone used by Salary.
bool parseServerDate(const char* header, std::tm& local) {
    std::tm date{};
    const char* end = strptime(header, "%a, %d %b %Y %H:%M:%S GMT", &date);
    if (!end || *end || date.tm_year < 124 || date.tm_year >= 200) return false;
    int day = date.tm_mday;
    if (std::mktime(&date) == -1 || date.tm_mday != day) return false;
    date.tm_hour += 3;
    if (std::mktime(&date) == -1) return false;
    local = date;
    return true;
}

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

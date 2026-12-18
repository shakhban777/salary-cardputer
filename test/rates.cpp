#include "rates.h"
#include <cassert>
#include <cmath>
#include <fstream>
#include <string>

using namespace salary;

int main() {
    std::tm local{};
    assert(parseServerDate("Fri, 18 Dec 2026 07:36:40 GMT", local));
    assert(local.tm_mday == 18 && local.tm_hour == 10 && local.tm_min == 36);
    assert(parseServerDate("Thu, 31 Dec 2026 21:00:00 GMT", local));
    assert(local.tm_year == 127 && local.tm_mon == 0 && local.tm_mday == 1 && local.tm_hour == 0);
    assert(parseServerDate("Mon, 28 Feb 2028 23:59:59 GMT", local));
    assert(local.tm_mon == 1 && local.tm_mday == 29);
    for (auto invalid : {"", "Fri, 31 Feb 2026 07:36:40 GMT", "Fri, 18 Dec 2026 07:36:40 PST",
                         "Fri, 18 Dec 2026 07:36:40 GMT!", "Thu, 01 Jan 1970 00:00:00 GMT"}) {
        assert(!parseServerDate(invalid, local));
    }
    std::ifstream fixture("rates-2026-12-17.json");
    std::string json((std::istreambuf_iterator<char>(fixture)), {});
    const int month = monthKey(2026, 12);
    History history;
    assert(parseRates(json.c_str(), month, history));
    assert(std::abs(history.at(month - 1) - 82.21) < 0.00001 && std::abs(history.at(month) - 83.13) < 0.00001);
    assert(!parseRates(json.c_str(), month + 1, history));
    assert(!parseRates("[]", month, history));
    assert(!parseRates("<html>", month, history));
    assert(!parseRates(json.substr(0, 512).c_str(), month, history));
    for (auto invalid : {"-1", "0", "null", "\"83.13\"", "1e99"}) {
        std::string wrong = json;
        wrong.replace(wrong.find("83.13"), 5, invalid);
        assert(!parseRates(wrong.c_str(), month, history));
    }
    json.replace(json.find("2025-02"), 7, "2025-01");
    assert(!parseRates(json.c_str(), month, history));
    assert(history.last == month && std::abs(history.at(month) - 83.13) < 0.00001);
}

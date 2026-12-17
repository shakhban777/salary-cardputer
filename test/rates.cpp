#include "rates.h"
#include <cassert>
#include <cmath>
#include <fstream>
#include <string>

using namespace kopeika;

int main() {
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

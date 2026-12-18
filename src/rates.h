#pragma once

#include "salary.h"
#include <ctime>

namespace salary {
bool parseServerDate(const char* header, std::tm& local);
bool parseRates(const char* json, int last, History& out);
}

#pragma once

#include "salary.h"

namespace kopeika {
bool parseRates(const char* json, int last, History& out);
}

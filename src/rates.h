#pragma once

#include "salary.h"

namespace salary {
bool parseRates(const char* json, int last, History& out);
}

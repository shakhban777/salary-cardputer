#pragma once

#include "salary.h"

struct Network {
    char ssid[33] = {};
    char password[64] = {};
};

struct SyncResult {
    kopeika::History history;
    int date = 0; // YYYYMMDD in UTC+3
    int status = 0;
};

enum Failure { NoWifi = -100, NoClock, BadData, NoMemory };

bool startSync(const Network& network);
bool pollSync(SyncResult& result);

#pragma once

namespace kopeika {

// January = year * 12. Consecutive months remain consecutive across New Year.
constexpr int monthKey(int year, int month) { return year * 12 + month - 1; }
constexpr int count = 24;

struct History {
    int last = 0;
    double rates[count] = {};
    double at(int month) const;
    bool valid() const;
};

struct Pay {
    double gross, tax, net, balance, advance;
    int bonus;
};

struct Forecast {
    Pay current, next;
};

enum Series { Rate, Gross, Net, Tax };

Forecast forecast(const History& history, int usd, double manual = -1);
void chart(const History& history, int usd, Series series, double values[12]);
int payDay(int month, int target);
}

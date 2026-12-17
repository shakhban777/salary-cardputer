#include "salary.h"
#include <cmath>

namespace kopeika {

double History::at(int month) const {
    int i = month - last + count - 1;
    return i >= 0 && i < count ? rates[i] : 0;
}

bool History::valid() const {
    if (last < monthKey(2024, 1) || last >= monthKey(2100, 1)) return false;
    for (double rate : rates) {
        if (!(rate > 0 && rate <= 10000)) return false;
    }
    return true;
}

static double money(double n) {
    return std::round(n * 100) / 100;
}

// Round only the difference between annual totals.
static double annualTax(double income) {
    constexpr double limits[] = {2400000, 5000000, 20000000, 50000000};
    constexpr double rates[] = {0.13, 0.15, 0.18, 0.20, 0.22};
    double sum = 0, start = 0;
    int i = 0;
    for (double limit : limits) {
        if (income <= limit) break;
        sum += (limit - start) * rates[i++];
        start = limit;
    }
    return sum + (income - start) * rates[i];
}

static Pay payment(int usd, double rate, double before, double manual = -1) {
    double raw = manual >= 0 ? manual : (rate - 50) * 2;
    int bonus = raw > 0 ? int(std::ceil(money(raw))) : 0;
    double gross = money(usd * (50 + bonus / 2.0));
    double advance = money(usd * 50.0 * 0.6);
    double after = annualTax(before + gross);
    double tax = money(after - annualTax(before));
    double net = money(gross - tax);
    // The advance is the second payment and can fall in a different band.
    advance = money(advance - money(after - annualTax(before + gross - advance)));
    return {gross, tax, net, money(net - advance), advance, bonus};
}

Forecast forecast(const History& history, int usd, double manual) {
    if (!history.valid()) return {};
    const int month = history.last;
    double before = 0;
    for (int m = month - month % 12; m < month; ++m) {
        before += payment(usd, history.at(m - 1), before).gross;
    }
    Pay current = payment(usd, history.at(month - 1), before, manual);
    double nextBase = month % 12 == 11 ? 0 : before + current.gross;
    return {current, payment(usd, history.at(month), nextBase)};
}

void chart(const History& history, int usd, Series series, double values[12]) {
    // Charts use the rate month itself, unlike the payout forecast.
    double before = 0;
    for (int i = 0; i < count; ++i) {
        int month = history.last - count + 1 + i;
        if (month % 12 == 0) before = 0;
        double rate = history.rates[i];
        Pay pay = payment(usd, rate, before);
        before += pay.gross;
        if (i < count - 12) continue;
        values[i - (count - 12)] = series == Rate ? rate : series == Gross ? pay.gross :
                                    series == Net ? pay.net : pay.tax;
    }
}

int payDay(int month, int target) {
    int year = month / 12, m = month % 12 + 1;
    bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    if (target == 29 && m == 2 && !leap) target = 28;
    // Gregorian calendar, Sunday = 0.
    constexpr int offsets[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (m < 3) --year;
    int day = (year + year/4 - year/100 + year/400 + offsets[m-1] + target) % 7;
    return target - (day == 0 ? 2 : day == 6 ? 1 : 0);
}
}

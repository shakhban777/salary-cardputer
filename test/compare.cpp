#include "salary.h"
#include <cassert>
#include <iomanip>
#include <iostream>

using namespace kopeika;

int main() {
    assert(payDay(monthKey(2026, 2), 29) == 27);
    assert(payDay(monthKey(2024, 2), 29) == 29);
    assert(payDay(monthKey(2026, 6), 14) == 12);
    assert(payDay(monthKey(2026, 11), 14) == 13);
    History history;
    assert(!history.valid());
    int usd;
    double manual;
    std::cout << std::fixed << std::setprecision(2);
    while (std::cin >> history.last >> usd >> manual) {
        for (double& rate : history.rates) std::cin >> rate;
        assert(history.valid());
        Forecast result = forecast(history, usd, manual);
        for (Pay pay : {result.current, result.next}) {
            std::cout << pay.gross << ' ' << pay.net << ' ' << pay.balance << ' '
                      << pay.advance << ' ' << pay.bonus << ' ' << pay.tax << ' ';
        }
        for (Series series : {Rate, Gross, Net, Tax}) {
            double values[12];
            chart(history, usd, series, values);
            for (double value : values) std::cout << value << ' ';
        }
        std::cout << '\n';
    }
}

// SPDX-License-Identifier: Apache-2.0
#include <chrono>
using namespace std::chrono;

static_assert((year(2000)/month(2)/day(29)).ok());
static_assert(!(year(1900)/2/29).ok());
static_assert(!(year(2024)/13/1).ok());
static_assert(!(year(2024)/1/0).ok());
static_assert(sys_days{year(1970)/1/1}.time_since_epoch().count() == 0);
static_assert(year_month_day(sys_days{days(-1)}) == year(1969)/12/31);
static_assert(sys_days{year(2023)/2/29} == sys_days{year(2023)/3/1});

int main() {
    if (sys_days{year(1)/1/1}.time_since_epoch().count() != -719162) return 1;
    if (sys_days{year(9999)/12/31}.time_since_epoch().count() != 2932896) return 2;
    if (sys_days{year(0)/3/1}.time_since_epoch().count() != -719468) return 3;
    if (year_month_day(sys_days{year::min()/1/1}) != year::min()/1/1) return 4;
    if (year_month_day(sys_days{year::max()/12/31}) != year::max()/12/31) return 5;
    long offset = 0;
    const unsigned lengths[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    for (int y = 1970; y < 2370; ++y) {
        for (unsigned m = 1; m <= 12; ++m) {
            const auto last = lengths[m-1] + (m == 2 && y%4 == 0 && (y%100 != 0 || y%400 == 0));
            if ((year(y)/month(m)/day(last + 1)).ok()) return 6;
            for (unsigned d = 1; d <= last; ++d, ++offset) {
                const auto value = year(y)/month(m)/day(d);
                if (!value.ok() || sys_days(value).time_since_epoch().count() != offset) return 7;
                if (year_month_day(sys_days{days(offset)}) != value) return 8;
            }
        }
    }
    return offset == 146097 ? 42 : 9;
}

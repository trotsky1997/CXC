// SPDX-License-Identifier: Apache-2.0
#include "abi.h"
extern "C" Mixed cxc_mixed(Mixed value, long delta) {
    return Mixed{value.real + 0.5, value.integer - delta};
}
extern "C" Wide cxc_wide(Wide value, long delta) {
    return Wide{value.first + delta, value.middle - 0.5, value.last - delta};
}
extern "C" double cxc_spill(long a, long b, long c, long d, long e, long f, Mixed m, double tail) {
    return a+b+c+d+e+f + m.integer*2 + m.real*4 + tail;
}
extern "C" int cxc_check(long seed) {
    Mixed m = host_mixed(Mixed{1.25, seed}, 3);
    Wide w = host_wide(Wide{seed, 2.5, seed+7}, 4);
    double value = host_spill(1,2,3,4,5,6,Mixed{1.5,seed},0.25);
    return m.real == 0.75 && m.integer == seed+3 &&
           w.first == seed-4 && w.middle == 3.0 && w.last == seed+11 &&
           value == 27.25+seed*2;
}

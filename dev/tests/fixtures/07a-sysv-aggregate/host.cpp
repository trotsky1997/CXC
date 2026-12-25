// SPDX-License-Identifier: Apache-2.0
#include "abi.h"
extern "C" Mixed host_mixed(Mixed value, long delta) {
    return Mixed{value.real - 0.5, value.integer + delta};
}
extern "C" Wide host_wide(Wide value, long delta) {
    return Wide{value.first - delta, value.middle + 0.5, value.last + delta};
}
extern "C" double host_spill(long a, long b, long c, long d, long e, long f, Mixed m, double tail) {
    return a+b+c+d+e+f + m.integer*2 + m.real*4 + tail;
}
int main(int argc, char**) {
    const long seeds[] = {-3L, 0L, 11L};
    for (long s : seeds) {
        Mixed m = cxc_mixed(Mixed{1.25,s},3);
        Wide w = cxc_wide(Wide{s,2.5,s+7},4);
        double spill = cxc_spill(1,2,3,4,5,6,Mixed{1.5,s},0.25);
        if (m.real != 1.75 || m.integer != s-3 ||
            w.first != s+4 || w.middle != 2.0 || w.last != s+3 ||
            spill != 27.25+s*2 || !cxc_check(s))
            return 1;
    }
    return argc == 1 ? 0 : 2;
}

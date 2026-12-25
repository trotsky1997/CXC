// SPDX-License-Identifier: Apache-2.0
#include <cstdio>
#include <climits>
extern "C" int checked_quotient(int);
extern "C" int checked_remainder(int);
extern "C" int signed_quotient(int);
extern "C" int signed_remainder(int);
extern "C" int checked_other(int);
static int negative_calls;
extern "C" int negative_path(int) { ++negative_calls; return -999; }
struct Case { int input, quotient, remainder, other; };
int main()
{
    static_assert(INT_MAX == 2147483647);
    const Case cases[] = {
        {0,0,0,0}, {1,0,1,1}, {15,0,15,0}, {16,1,0,1}, {17,1,1,2},
        {2147483647,134217727,15,7},
        {-1,0,-1,-999}, {-15,0,-15,-999}, {-16,-1,0,-999}, {-17,-1,-1,-999},
        {-2147483647-1,-134217728,0,-999}
    };
    for (const auto& c : cases) {
        const int wanted_q = c.input < 0 ? -999 : c.quotient;
        const int wanted_r = c.input < 0 ? -999 : c.remainder;
        int before = negative_calls;
        if (signed_quotient(c.input) != c.quotient ||
            signed_remainder(c.input) != c.remainder ||
            checked_quotient(c.input) != wanted_q ||
            checked_remainder(c.input) != wanted_r ||
            checked_other(c.input) != c.other ||
            negative_calls - before != (c.input < 0 ? 3 : 0)) {
            std::fprintf(stderr, "value/effect mismatch for %d\n", c.input);
            return 1;
        }
    }
}

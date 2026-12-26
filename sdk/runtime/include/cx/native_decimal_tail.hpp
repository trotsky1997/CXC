// SPDX-License-Identifier: Apache-2.0
#pragma once

namespace cx::rt {
// Native Linux x64 decimal conversion. The caller owns all 21 bytes;
// the returned offset identifies the exact counted suffix, without NUL.
inline unsigned native_decimal_tail(char (&digits)[21],
                                   unsigned long long magnitude,
                                   bool negative) noexcept {
    static_assert(sizeof(unsigned long long)==8);
    unsigned first=21;
    do {
        digits[--first]=static_cast<char>('0'+magnitude%10ULL);
        magnitude/=10ULL;
    } while(magnitude);
    if(negative)digits[--first]='-';
    return first;
}
}

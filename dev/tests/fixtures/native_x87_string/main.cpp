// SPDX-License-Identifier: Apache-2.0
#include <string>
#include <cstring>
#include <unistd.h>

static_assert(sizeof(long double) == 16 && __LDBL_MANT_DIG__ == 64 && __LDBL_MAX_EXP__ == 16384);

struct Number {
    unsigned long long significand;
    unsigned short sign_exponent;
};

constexpr Number corpus[] = {
#include "x87_cases.inc"
};

int main() {
#if __cplusplus > 202302L
    if (std::to_string(1.5L) != "1.5" || std::to_string(1.5) != "1.5" || std::to_string(1.5f) != "1.5") return 1;
    if (std::to_string(1.0L + 0x1p-63L) != "1.0000000000000000001") return 2;
#else
    if (std::to_string(1.5L) != "1.500000" || std::to_string(1.5) != "1.500000" ||
        std::to_string(1.5f) != "1.500000") return 3;
#endif
    for (const auto& bits : corpus) {
        long double value = 0;
        auto* p = reinterpret_cast<unsigned char*>(&value);
        std::memcpy(p, &bits.significand, 8);
        std::memcpy(p + 8, &bits.sign_exponent, 2);
        auto text = std::to_string(value);
        if (text.empty() || text[text.size()] != 0) return 4;
        text += '\n';
        for (std::size_t i = 0; i < text.size();) {
            const auto n = write(1, text.data() + i, text.size() - i);
            if (n <= 0) return 5;
            i += static_cast<std::size_t>(n);
        }
    }
    return 42;
}

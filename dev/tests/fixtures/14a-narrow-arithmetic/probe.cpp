// SPDX-License-Identifier: Apache-2.0
using U64 = unsigned long long;
extern "C" unsigned narrow_add(unsigned x, unsigned y) {
    return static_cast<unsigned>(static_cast<U64>(x) + static_cast<U64>(y));
}
extern "C" unsigned narrow_sub(unsigned x, unsigned y) {
    return static_cast<unsigned>(static_cast<U64>(x) - static_cast<U64>(y));
}
extern "C" unsigned narrow_mul(unsigned x, unsigned y) {
    return static_cast<unsigned>(static_cast<U64>(x) * static_cast<U64>(y));
}
extern "C" unsigned narrow_const(unsigned x) {
    return static_cast<unsigned>(static_cast<U64>(x) + 4294967297ull);
}
// Control: a wide operand which is not a simple narrow extension.
extern "C" unsigned narrow_wide(U64 x, unsigned y) {
    return static_cast<unsigned>(x * static_cast<U64>(y));
}
// Control: a shift count valid in wide arithmetic but not in narrow arithmetic.
extern "C" unsigned narrow_shift(unsigned x) {
    return static_cast<unsigned>(static_cast<U64>(x) << 40);
}

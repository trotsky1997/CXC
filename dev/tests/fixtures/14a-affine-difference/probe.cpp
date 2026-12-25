// SPDX-License-Identifier: Apache-2.0
extern "C" unsigned affine_same32(unsigned x) {
    return ((x + 3u) * 13u + 9u) - (x * 13u + 2u);
}
extern "C" unsigned long long affine_same64(unsigned long long x) {
    return ((x - 2ull) * 17ull + 1ull) - ((x + 3ull) * 17ull + 4ull);
}
extern "C" unsigned affine_other_root(unsigned x, unsigned y) {
    return ((x + 3u) * 13u + 9u) - (y * 13u + 2u);
}
extern "C" unsigned affine_other_scale(unsigned x) {
    return (x * 13u + 9u) - (x * 11u + 2u);
}

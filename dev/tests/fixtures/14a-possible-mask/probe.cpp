// SPDX-License-Identifier: Apache-2.0
extern "C" unsigned keep_shift(unsigned x) {
    return (x << 4) & 0xfffffff0u;
}
extern "C" unsigned clear_shift(unsigned x) {
    return (x << 4) & 0xfu;
}
extern "C" unsigned partial_shift(unsigned x) {
    return (x << 4) & 0xf0u;
}
extern "C" unsigned keep_zext(unsigned short x) {
    return static_cast<unsigned>(x) & 0xffffu;
}
extern "C" unsigned clear_zext(unsigned short x) {
    return static_cast<unsigned>(x) & 0xffff0000u;
}
extern "C" unsigned sign_control(short x) {
    return static_cast<unsigned>(x) & 0xffff0000u;
}
extern "C" unsigned long long keep_shift64(unsigned long long x) {
    return (x << 8) & 0xffffffffffffff00ull;
}
extern "C" unsigned long long clear_shift64(unsigned long long x) {
    return (x << 8) & 0xffull;
}

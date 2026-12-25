// SPDX-License-Identifier: Apache-2.0
extern "C" long long shifted_sign64(long long x) {
    return static_cast<long long>(static_cast<int>(x>>32));
}
extern "C" int shifted_sign32(int x) {
    return static_cast<int>(static_cast<short>(x>>16));
}
extern "C" long long shifted_sign_deep(long long x) {
    return static_cast<long long>(static_cast<int>(x>>40));
}
extern "C" long long short_shift_control(long long x) {
    return static_cast<long long>(static_cast<int>(x>>31));
}
extern "C" long long logical_shift_control(unsigned long long x) {
    return static_cast<long long>(static_cast<int>(x>>32));
}

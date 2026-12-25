// SPDX-License-Identifier: Apache-2.0
extern "C" unsigned short drop_high_or(unsigned x) {
    return static_cast<unsigned short>(x|0xabcd0000u);
}
extern "C" unsigned short drop_high_xor(unsigned x) {
    return static_cast<unsigned short>(x^0xffff0000u);
}
extern "C" unsigned drop_high_chain(unsigned long long x) {
    return static_cast<unsigned>(((x|0x8888000000000000ull)^0xffff000000000000ull)&0x55555555ffffffffull);
}
extern "C" unsigned short keep_low_or(unsigned x) {
    return static_cast<unsigned short>(x|0xabcd0010u);
}
extern "C" unsigned short keep_low_xor(unsigned x) {
    return static_cast<unsigned short>(x^0xffff0007u);
}
extern "C" unsigned widened_control(unsigned x) {
    return static_cast<unsigned>(static_cast<unsigned short>(x|0xabcd0000u));
}

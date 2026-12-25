// SPDX-License-Identifier: Apache-2.0
extern "C" unsigned ceil16(unsigned x) {return (x/16u+unsigned(x%16u!=0u))*16u;}
extern "C" unsigned long long ceil256(unsigned long long x) {
    return (x/256ull+static_cast<unsigned long long>(x%256ull!=0ull))*256ull;
}
extern "C" unsigned ceil16_existing(unsigned x) {
    unsigned f=unsigned(x!=0u);
    return ((x-f)/16u+f)*16u;
}
extern "C" unsigned ceil15_control(unsigned x) {
    return (x/15u+unsigned(x%15u!=0u))*15u;
}
extern "C" unsigned mismatch_divisor(unsigned x) {
    return (x/16u+unsigned(x%8u!=0u))*16u;
}
extern "C" unsigned mismatch_input(unsigned x,unsigned y) {
    return (x/16u+unsigned(y%16u!=0u))*16u;
}
extern "C" unsigned ceil16_mask(unsigned x) {
    return (x/16u+unsigned((x&15u)!=0u))*16u;
}

// SPDX-License-Identifier: Apache-2.0
extern "C" unsigned recur4(unsigned x) {
    x=(x&1u)?((x>>1)^0xa5a5a5a5u):(x>>1);
    x=(x&1u)?((x>>1)^0xa5a5a5a5u):(x>>1);
    x=(x&1u)?((x>>1)^0xa5a5a5a5u):(x>>1);
    x=(x&1u)?((x>>1)^0xa5a5a5a5u):(x>>1);
    return x;
}
extern "C" unsigned recur_inverted4(unsigned x) {
    x=(x&1u)?(x>>1):((x>>1)^0xa5a5a5a5u);
    x=(x&1u)?((x>>1)^0xa5a5a5a5u):(x>>1);
    x=(x&1u)?(x>>1):((x>>1)^0xa5a5a5a5u);
    x=(x&1u)?((x>>1)^0xa5a5a5a5u):(x>>1);
    return x;
}
extern "C" unsigned recur_short(unsigned x) {
    x=(x&1u)?((x>>1)^0xa5a5a5a5u):(x>>1);
    x=(x&1u)?((x>>1)^0xa5a5a5a5u):(x>>1);
    x=(x&1u)?((x>>1)^0xa5a5a5a5u):(x>>1);
    return x;
}

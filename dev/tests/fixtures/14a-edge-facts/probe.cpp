// SPDX-License-Identifier: Apache-2.0
extern "C" unsigned marker(unsigned);
extern "C" unsigned impossible(unsigned);
extern "C" unsigned edge_zero(unsigned x) {
    if(x==0u) {
        unsigned z=marker(x);
        if(x!=0u) return impossible(x);
        return z+7u;
    }
    unsigned z=marker(x);
    if(x==0u) return impossible(x);
    return z;
}
extern "C" unsigned edge_range(int x) {
    if(x<0) {
        if(x>=2) return impossible(1u);
        return marker(11u);
    }
    if(x>8) {
        if(x<=0) return impossible(2u);
        return marker(22u);
    }
    return marker(33u);
}
extern "C" unsigned merge_control(unsigned x) {
    unsigned z;
    if(x==0u) z=marker(10u);
    else z=marker(20u);
    if(x==0u) return z+1u;
    return z+2u;
}

// SPDX-License-Identifier: Apache-2.0
extern "C" unsigned signed_range(int x) {
    return x>=-7 && x<=15;
}
extern "C" unsigned wrap_range(unsigned x) {
    return x>=4294967293u || x<=2u;
}
extern "C" unsigned merged_mask(unsigned x) {
    return (x&0xf0u)==0xa0u && (x&0x0fu)==5u;
}
extern "C" unsigned contradictory_mask(unsigned x) {
    return (x&3u)==1u && (x&1u)==0u;
}
extern "C" unsigned separate_ranges(int x) {
    return (x>=-7 && x<=-3) || (x>=5 && x<=8);
}
extern "C" unsigned overlapping_mask(unsigned x) {
    return (x&0x3cu)==0x24u && (x&0x0fu)==5u;
}
extern "C" unsigned inequality_union(unsigned x) {
    return (x&0xf0u)!=0xa0u || (x&0x0fu)!=5u;
}
extern "C" unsigned conflicting_mask(unsigned x) {
    return (x&0x3cu)==0x24u && (x&0x0fu)==9u;
}
extern "C" unsigned equality_union_control(unsigned x) {
    return (x&0xf0u)==0xa0u || (x&0x0fu)==5u;
}

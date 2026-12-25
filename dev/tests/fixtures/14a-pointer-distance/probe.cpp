// SPDX-License-Identifier: Apache-2.0
extern "C" long long same_base(int* p,int i,int j) {
    return (p+i+3)-(p+j+1);
}
extern "C" long long fixed_distance(int* p,int i) {
    return (p+i+3)-(p+i-1);
}
extern "C" long long wide_distance(long long* p,int i,int j) {
    return (p+i+2)-(p+j+4);
}
extern "C" long long distinct_base(int* p,int* q,long long i,long long j) {
    return (p+i)-(q+j);
}
// The native rule requires bounded index magnitudes at the LowIR level.
extern "C" long long full_width_distance(int* p,long long i,long long j) {
    return (p+i+3)-(p+j+1);
}

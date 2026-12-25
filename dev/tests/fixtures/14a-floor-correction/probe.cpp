// SPDX-License-Identifier: Apache-2.0
extern "C" int floor_remainder32(int x) {
    int r=x%16;
    return r<0?r+16:r;
}
extern "C" long long floor_remainder64(long long x) {
    long long r=x%256;
    return r<0?r+256:r;
}
extern "C" int reconstructed_remainder(int x) {
    int r=x-(x/16)*16;
    return r<0?r+16:r;
}
extern "C" int nonpower_remainder(int x) {
    int r=x%15;
    return r<0?r+15:r;
}
extern "C" int ordinary_remainder(int x) {
    return x%16;
}

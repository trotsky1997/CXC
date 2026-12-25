// SPDX-License-Identifier: Apache-2.0
extern "C" unsigned marker(unsigned);
extern "C" unsigned safe_choice(int choose,unsigned a,unsigned b) {
    unsigned result;
    if(choose) result=a+7u;
    else result=b^5u;
    return result;
}
extern "C" unsigned conditional_div(unsigned d,unsigned x) {
    if(d) return x/d;
    return 99u;
}
extern "C" unsigned conditional_read(int choose,const unsigned* p) {
    if(choose) return *p;
    return 77u;
}
extern "C" unsigned conditional_call(int choose,unsigned x) {
    if(choose) return marker(x);
    return 88u;
}

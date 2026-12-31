// SPDX-License-Identifier: Apache-2.0
#include <cx/char_int_traits_core.hpp>
int main() {
    int neg=-1,zero=0,high=255,other=-2;
    int end=cx::rt::char_int_traits_core::eof();
    if(end!=-1)return 1;
    if(!cx::rt::char_int_traits_core::eq_int_type(end,neg))return 2;
    if(cx::rt::char_int_traits_core::eq_int_type(end,high))return 3;
    if(cx::rt::char_int_traits_core::not_eof(neg)!=zero)return 4;
    if(cx::rt::char_int_traits_core::not_eof(high)!=high)return 5;
    if(cx::rt::char_int_traits_core::not_eof(other)!=other)return 6;
    return 42;
}

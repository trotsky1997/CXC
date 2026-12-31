// SPDX-License-Identifier: Apache-2.0
#include <cx/reference_or_patterns.hpp>
using Q0=cx::rt::is_reference<int>;
using Q1=cx::rt::is_reference<const volatile int>;
using Q2=cx::rt::is_reference<const int&>;
using Q3=cx::rt::is_reference<volatile int&&>;
using Q4=cx::rt::is_reference<const int*>;
using Q5=cx::rt::is_reference<int* const>;
using Q6=cx::rt::is_reference<int* const&>;
using Q7=cx::rt::is_reference<const int*&&>;
using Q8=cx::rt::is_reference<unsigned long>;
using Q9=cx::rt::is_reference<const unsigned long&>;
using A0=int[Q0::value+1];
using A1=int[Q1::value+1];
using A2=int[Q2::value+1];
using A3=int[Q3::value+1];
using A4=int[Q4::value+1];
using A5=int[Q5::value+1];
using A6=int[Q6::value+1];
using A7=int[Q7::value+1];
using A8=int[Q8::value+1];
using A9=int[Q9::value+1];
int main(){
    A0 a0{1};
    A1 a1{3};
    A2 a2{5,6};
    A3 a3{7,8};
    A4 a4{9};
    A5 a5{11};
    A6 a6{13,14};
    A7 a7{15,16};
    A8 a8{17};
    A9 a9{19,20};
    if(a0[0]!=1)return 1;
    if(a1[0]!=3)return 1;
    if(a2[1]!=6)return 1;
    if(a3[1]!=8)return 1;
    if(a4[0]!=9)return 1;
    if(a5[0]!=11)return 1;
    if(a6[1]!=14)return 1;
    if(a7[1]!=16)return 1;
    if(a8[0]!=17)return 1;
    if(a9[1]!=20)return 1;
    return 42;
}

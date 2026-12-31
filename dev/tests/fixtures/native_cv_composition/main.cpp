// SPDX-License-Identifier: Apache-2.0
#include <cx/cv_composition_patterns.hpp>
using P0=cx::rt::remove_cv<const int>;using R0=typename P0::type;
using P1=cx::rt::remove_cv<volatile unsigned>;using R1=typename P1::type;
using P2=cx::rt::remove_cv<const volatile bool>;using R2=typename P2::type;
using P3=cx::rt::remove_cv<const int&>;using R3=typename P3::type;
using P4=cx::rt::remove_cv<volatile int&&>;using R4=typename P4::type;
using P5=cx::rt::remove_cv<const int* const>;using R5=typename P5::type;
using P6=cx::rt::remove_cvref<const int&>;using R6=typename P6::type;
using P7=cx::rt::remove_cvref<volatile unsigned&&>;using R7=typename P7::type;
using P8=cx::rt::remove_cvref<const volatile bool>;using R8=typename P8::type;
using P9=cx::rt::remove_cvref<const int* const&>;using R9=typename P9::type;
int main(){
    R0 a=42;R1 b=7u;R2 c=true;R6 d=3;R7 e=4u;R8 f=false;
    if(a!=42||b!=7u||!c||d!=3||e!=4u||f)return 1;
    return 42;
}

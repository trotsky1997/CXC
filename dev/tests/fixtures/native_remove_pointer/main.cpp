// SPDX-License-Identifier: Apache-2.0
#include <cx/remove_pointer_patterns.hpp>
using Q0=cx::rt::remove_pointer<int>;using R0=typename Q0::type;
using Q1=cx::rt::remove_pointer<const int>;using R1=typename Q1::type;
using Q2=cx::rt::remove_pointer<volatile unsigned>;using R2=typename Q2::type;
using Q3=cx::rt::remove_pointer<int*>;using R3=typename Q3::type;
using Q4=cx::rt::remove_pointer<const int*>;using R4=typename Q4::type;
using Q5=cx::rt::remove_pointer<int* const>;using R5=typename Q5::type;
using Q6=cx::rt::remove_pointer<const volatile int* const>;using R6=typename Q6::type;
using Q7=cx::rt::remove_pointer<unsigned* volatile>;using R7=typename Q7::type;
using Q8=cx::rt::remove_pointer<bool* const volatile>;using R8=typename Q8::type;
using Q9=cx::rt::remove_pointer<const int&>;using R9=typename Q9::type;
using Q10=cx::rt::remove_pointer<int*&>;using R10=typename Q10::type;
using Q11=cx::rt::remove_pointer<const int*&&>;using R11=typename Q11::type;
using ExistingPointer=cx::rt::is_pointer<int*>;using ExistingCells=int[ExistingPointer::value+1];
int main(){ExistingCells cells{2,3};R0 a=1;R3 b=7;R5 c=42;R7 d=9u;R8 e=true;
if(cells[1]!=3||a!=1||b!=7||c!=42||d!=9u||!e)return 1;return 42;}

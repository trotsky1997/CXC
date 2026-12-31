// SPDX-License-Identifier: Apache-2.0
#include <cx/trivial_copy_patterns.hpp>
enum class Tag:unsigned char{None,One};
struct Record{Tag tag;unsigned long index;};
struct Limits{unsigned long a,b,c,d;};
using Q0=cx::rt::is_trivially_copyable<int>;using A0=int[Q0::value+1];
using Q1=cx::rt::is_trivially_copyable<const volatile int>;using A1=int[Q1::value+1];
using Q2=cx::rt::is_trivially_copyable<bool>;using A2=int[Q2::value+1];
using Q3=cx::rt::is_trivially_copyable<unsigned char>;using A3=int[Q3::value+1];
using Q4=cx::rt::is_trivially_copyable<unsigned long>;using A4=int[Q4::value+1];
using Q5=cx::rt::is_trivially_copyable<Record>;using A5=int[Q5::value+1];
using Q6=cx::rt::is_trivially_copyable<const Record>;using A6=int[Q6::value+1];
using Q7=cx::rt::is_trivially_copyable<Limits>;using A7=int[Q7::value+1];
using Q8=cx::rt::is_trivially_copyable<int&>;using A8=int[Q8::value+1];
using Q9=cx::rt::is_trivially_copyable<const Record&>;using A9=int[Q9::value+1];
using Q10=cx::rt::is_trivially_copyable<Limits&&>;using A10=int[Q10::value+1];
using Q11=cx::rt::is_trivially_copyable<void>;using A11=int[Q11::value+1];
int main(){
A0 a0{1,31};
A1 a1{2,32};
A2 a2{3,33};
A3 a3{4,34};
A4 a4{5,35};
A5 a5{6,36};
A6 a6{7,37};
A7 a7{8,38};
A8 a8{9};
A9 a9{10};
A10 a10{11};
A11 a11{12};
if(a0[1]!=31)return 1;
if(a1[1]!=32)return 1;
if(a2[1]!=33)return 1;
if(a3[1]!=34)return 1;
if(a4[1]!=35)return 1;
if(a5[1]!=36)return 1;
if(a6[1]!=37)return 1;
if(a7[1]!=38)return 1;
if(a8[0]!=9)return 1;
if(a9[0]!=10)return 1;
if(a10[0]!=11)return 1;
if(a11[0]!=12)return 1;
return 42;}

// SPDX-License-Identifier: Apache-2.0
import std;
int main() {
    std::array<int,3> values{1,2,3};
    auto sum=std::apply([](int a,int b,int c){return a+b+c;},values);
    std::optional<int> maybe=sum;
    auto mapped=maybe.transform([](int n){return n*2;});
    if(mapped!=12 || std::get<2>(values)!=3) return 1;
    if(std::exp2(10.0)!=1024.0 || std::log2(0x1p-1074)!=-1074.0) return 2;
    if(std::sin(0.0)!=0.0 || std::cos(0.0)!=1.0 || std::tan(0.0)!=0.0) return 3;
    double sine=0,cosine=0;
    if(!cx_math_sincos(0.0,&sine,&cosine) || sine!=0.0 || cosine!=1.0) return 4;
    return 0;
}

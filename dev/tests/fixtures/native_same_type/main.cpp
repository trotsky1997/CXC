// SPDX-License-Identifier: Apache-2.0
#include <cx/same_type_patterns.hpp>
using Eq=cx::rt::is_same<int,int>;
using Ne=cx::rt::is_same<int,unsigned>;
using Cv=cx::rt::is_same<const int,int>;
using RefEq=cx::rt::is_same<int&,int&>;
using RefNe=cx::rt::is_same<int&,int&&>;
using U64Eq=cx::rt::is_same<unsigned long,unsigned long>;
using A=int[Eq::value+1];
using B=int[Ne::value+1];
using C=int[Cv::value+1];
using D=int[RefEq::value+1];
using E=int[RefNe::value+1];
using F=int[U64Eq::value+1];
int main(){
    A a{1,2};B b{3};C c{4};D d{5,6};E e{7};F f{8,9};
    if(a[1]!=2||b[0]!=3||c[0]!=4||d[1]!=6||e[0]!=7||f[1]!=9)return 1;
    return 42;
}

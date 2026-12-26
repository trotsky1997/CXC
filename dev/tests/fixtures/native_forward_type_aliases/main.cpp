// SPDX-License-Identifier: Apache-2.0
#include <cx/type_identity_patterns.hpp>
using A=cx::rt::type_identity_t<int>;
using B=cx::rt::type_identity_t<unsigned int>;
using C=cx::rt::type_identity_t<bool>;
using D=cx::rt::remove_reference_t<int>;
using E=cx::rt::remove_reference_t<int&>;
using F=cx::rt::remove_reference_t<unsigned int&&>;
using G=cx::rt::remove_reference_t<bool&>;
int main(){
    A a=42;B b=1u;C c=true;D d=3;E e=4;F f=5u;G g=false;
    if(a!=42||b!=1u||!c||d!=3||e!=4||f!=5u||g)return 1;
    return 42;
}

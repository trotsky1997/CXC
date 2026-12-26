// SPDX-License-Identifier: Apache-2.0
#include <cx/type_identity_patterns.hpp>
// Each alias actually selects one existing project-owned primary or
// partial type transformation; only concrete scalar values reach runtime.
using A=typename cx::rt::type_identity<int>::type;
using B=typename cx::rt::remove_reference<int>::type;
using C=typename cx::rt::remove_reference<int&>::type;
using D=typename cx::rt::remove_reference<int&&>::type;
using E=typename cx::rt::remove_const<unsigned int>::type;
using F=typename cx::rt::remove_const<const int>::type;
using G=typename cx::rt::remove_volatile<bool>::type;
using H=typename cx::rt::remove_volatile<volatile bool>::type;
using I=typename cx::rt::trait_detail::remove_pointer_impl<int>::type;
using J=typename cx::rt::trait_detail::remove_pointer_impl<int*>::type;
int main() {
    A a=42; B b=1; C c=2; D d=3; E e=4u; F f=5; G g=true; H h=false; I i=6; J j=7;
    if(a!=42||b!=1||c!=2||d!=3||e!=4u||f!=5||!g||h||i!=6||j!=7)return 1;
    return 42;
}

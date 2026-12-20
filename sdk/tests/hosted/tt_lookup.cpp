template<class X> struct A { static constexpr int x=1;using value=X; }; template<class X> struct B { static constexpr int x=2;using value=X; };
template<template<class>class...T> constexpr int test(){return T...[0]<char>::x;} static_assert(test<A,B>()==1);

template<class X> struct A { static constexpr int x=1;using value=X; }; template<class X> struct B { static constexpr int x=2;using value=X; };
template<template<class>class...T> constexpr auto test(){return T...[1]<char>{};} static_assert(test<A,B>().x==2);

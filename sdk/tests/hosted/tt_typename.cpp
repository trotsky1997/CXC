template<class X> struct A { static constexpr int x=1;using value=X; }; template<class X> struct B { static constexpr int x=2;using value=X; };
template<template<class>class...T> using X=typename T...[1]<long>::value;static_assert(__is_same(X<A,B>,long));

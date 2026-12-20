template<class X> struct A { static constexpr int x=1;using value=X; }; template<class X> struct B { static constexpr int x=2;using value=X; };
template<template<class>class...T>struct sel{using L=T...[0]<short>;using R=T...[0]<int>;static_assert(!__is_same(L,R));};static_assert(sizeof(sel<A,B>)==1);

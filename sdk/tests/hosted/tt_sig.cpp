template<class X> struct A { static constexpr int x=1;using value=X; }; template<class X> struct B { static constexpr int x=2;using value=X; };
template<template<class>class...T> T...[0]<long> test(){return {};} static_assert(decltype(test<A,B>())::x==1); auto x=test<A,B>();

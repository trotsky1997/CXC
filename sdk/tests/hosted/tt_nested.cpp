template<class X> struct A { static constexpr int x=1;using value=X; }; template<class X> struct B { static constexpr int x=2;using value=X; };
template<class...U>struct tuple{ };template<template<class>class...T>struct seq { template<class...U>using map=tuple<T...[0]<U>...>; };static_assert(__is_same(seq<A,B>::map<int,double>,tuple<A<int>,A<double>>));

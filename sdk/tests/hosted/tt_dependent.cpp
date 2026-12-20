template<class X> struct A { static constexpr int x=1;using value=X; }; template<class X> struct B { static constexpr int x=2;using value=X; };
template<template<class>class...T>struct seq { template<int N>using at=T...[N]<float>; };static_assert(seq<A,B>::at<1>::x==2);

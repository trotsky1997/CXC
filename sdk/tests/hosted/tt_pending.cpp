template<class X> struct A { static constexpr int x=1;using value=X; }; template<class X> struct B { static constexpr int x=2;using value=X; };
template<class T> using only_if_pointer=typename T::missing;template<template<class>class...T>using X=T...[1]<int>;static_assert(X<only_if_pointer,A>::x==1);

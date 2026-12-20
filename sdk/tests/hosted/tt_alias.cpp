template<class X> struct A { static constexpr int x=1;using value=X; }; template<class X> struct B { static constexpr int x=2;using value=X; };
template<class T> using Ptr=T*; template<template<class>class...T> using X=T...[1]<const int>;static_assert(__is_same(X<A,Ptr>, const int*));

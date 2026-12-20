template<class X> struct A { static constexpr int x=1;using value=X; }; template<class X> struct B { static constexpr int x=2;using value=X; };
template<template<class>class X>struct Tag{using V=X<int>;}; template<template<class>class...T>using Select=Tag<T...[1]>;static_assert(Select<A,B>::V::x==2);

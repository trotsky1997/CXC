template<class X> struct A { static constexpr int x=1; }; template<class X> struct B { static constexpr int x=2; };
template<template<class> class... TT> struct select { using type=TT...[1]<int>; }; static_assert(select<A,B>::type::x==2);

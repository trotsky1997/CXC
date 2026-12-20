template<class X> struct A { static constexpr int x=1;using value=X; }; template<class X> struct B { static constexpr int x=2;using value=X; };
template<template<class>class...Ts> concept pair=requires{typename Ts...[1]<int>;};static_assert(pair<A,B> && !pair<A>);

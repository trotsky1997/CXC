template<class X> struct A { static constexpr int x=1;using value=X; }; template<class X> struct B { static constexpr int x=2;using value=X; };
template<class... T>struct Sum{static constexpr int x=sizeof...(T);}; template<template<class...>class...Ts>using X=Ts...[0]<char,int,long>; static_assert(X<Sum,A>::x==3);

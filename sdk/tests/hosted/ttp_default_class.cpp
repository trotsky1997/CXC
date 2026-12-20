template<class T> concept A=sizeof(T)>1;
template<class T> constexpr int B=sizeof(T);
template<template<class=char> concept P, template<class=short> auto V> struct S {
static_assert(!P<>); static_assert(V<> == sizeof(short));};
S<A,B> s;

template<int N> concept Even=(N%2==0);
template<int N> constexpr int Square=N*N;
template<template<int> concept P,template<int> auto V, int N> struct Eval{ static_assert(P<V<N>>); };
template<template<int> concept P,template<int> auto V> using L=Eval<P,V,2>;
L<Even,Square> ex;

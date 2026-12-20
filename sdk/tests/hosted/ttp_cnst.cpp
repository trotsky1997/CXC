template<int N> concept C=N>0;
template<int N> constexpr auto Q=N+1;
template<template<int> concept P,template<int> auto V> constexpr auto p(){
  if constexpr (P<3>) return V<4>; else return V<0>;
}
static_assert(p<C,Q>() == 5);

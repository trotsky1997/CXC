template<class T> struct C { template<template<class> auto V> static constexpr auto f(){return V<T>;} };
template<class T> constexpr auto Size=sizeof(T);
static_assert(C<long>::f<Size>()==sizeof(long));

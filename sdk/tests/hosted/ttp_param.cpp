#include <concepts>
template<template<class> concept C, C T> constexpr T incr(T a){return a+1;}
static_assert(incr<std::integral>(2)==3);
template<template<class> concept C> constexpr auto f(C auto a){ return a; }
static_assert(f<std::integral>(1)==1);

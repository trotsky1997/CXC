#include <concepts>
#include <type_traits>
template<template<class> concept P=std::integral,template<class> auto V=std::is_integral_v>
struct D { static_assert(P<int> == V<int>); };
D<> d;

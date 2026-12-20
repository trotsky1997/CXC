#include <concepts>
template<template<class> concept P> struct A { template<P T> constexpr auto operator()(T t) const {return t+1;} };
static_assert(A<std::integral>{}(2)==3);
template<template<class> concept P> concept Good = P<int>;
static_assert(Good<std::integral>);
static_assert(!Good<std::floating_point>);

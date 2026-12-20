#include <concepts>
template<template<class> concept Pred, class T> requires Pred<T>
constexpr bool test(T){ return true; }
template<template<class> concept Pred> constexpr bool test(...){ return false; }
static_assert(test<std::integral>(42)); static_assert(!test<std::integral>(2.0));

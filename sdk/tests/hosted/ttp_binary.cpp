#include <concepts>
template<template<class,class> concept Same, Same<int> T>
constexpr bool check(T a) { return Same<T,int> && a==5; }
static_assert(check<std::same_as>(5));

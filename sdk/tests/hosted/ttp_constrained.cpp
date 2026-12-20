#include <concepts>
template<std::integral T> inline constexpr T zero=0;
template<template<std::integral> auto V>constexpr int id(){return V<int>;}
static_assert(id<zero>()==0);

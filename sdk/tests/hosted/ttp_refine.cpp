#include <concepts>
template<template<class> concept P> struct Tag {};
template<template<class> concept P> constexpr int sel(Tag<P>) requires P<int> { return 1; }
template<template<class> concept P> constexpr int sel(Tag<P>) { return 2; }
static_assert(sel(Tag<std::integral>{})==1);
static_assert(sel(Tag<std::floating_point>{})==2);

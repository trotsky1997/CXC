template<class T> concept Big=sizeof(T)>1;
template<template<class> concept P>struct Tag{};
template<template<class> concept P>constexpr auto f(Tag<P>){return P<int>;}
static_assert(f(Tag<Big>{}));

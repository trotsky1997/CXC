template<class T> concept A=sizeof(T)>1;
template<class T> concept B=sizeof(T)<8;
template<class T> inline constexpr auto N=sizeof(T);
template<class T> inline constexpr auto V=8;
template<template<class> concept... Ps> constexpr bool all=(Ps<int>&&...);
template<template<class> auto... Vs> constexpr auto sum=(Vs<int>+...);
static_assert(all<A,B>); static_assert(sum<N,V> == sizeof(int)+8);

template<class T> concept A=sizeof(T)>0;
template<template<class> concept P,class T> struct Tag{};
template<template<class> concept P,class T> requires A<T> constexpr int f(Tag<P,T>){return 1;}
template<template<class> concept P,class T> requires P<T> constexpr int f(Tag<P,T>){return 2;}
static_assert(f(Tag<A,int>{})==1);

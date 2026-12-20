template<class T> struct C { template<template<class> concept P> static constexpr auto f(){return P<T>;} };
template<class T> concept Big=sizeof(T)>1;
static_assert(C<int>::f<Big>());

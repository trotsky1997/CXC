export module cxc.ttp;
export template<template<class> concept P,template<class> auto V> struct traits {
  template<class T> static constexpr auto query() {
    if constexpr (P<T>) return V<T>;
    return decltype(V<T>)(0);
  }
};
export template<template<class> concept C, C T> auto inc(T v){ return v+1; }

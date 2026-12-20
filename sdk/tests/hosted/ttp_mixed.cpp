template<class T> concept Positive=sizeof(T)>0;
template<class T> constexpr int Size=sizeof(T);
template<class T> struct ABC{};
template<template<class> concept P> constexpr int select(){return P<int> ? 3 : -3;}
template<template<class> auto V> constexpr int select(){return V<char>+1;}
template<template<class> typename T> constexpr int select(){return sizeof(T<int>);}
static_assert(select<Positive>()==3);
static_assert(select<Size>()==2);
static_assert(select<ABC>()==1);

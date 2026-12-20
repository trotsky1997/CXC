template<class T> concept Valid=sizeof(T)>1;
template<class T> inline constexpr auto Size=sizeof(T);
template<template<class> concept P, template<class> auto V> struct S {
 static_assert(P<int>); static_assert(!P<char>); static constexpr auto n=V<int>;
};
static_assert(S<Valid,Size>::n==sizeof(int));
static_assert(__cpp_template_parameters >= 202502L);

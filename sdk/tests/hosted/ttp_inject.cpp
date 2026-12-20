template<class T> concept C=sizeof(T)>1;
template<class T> constexpr auto Q=sizeof(T);
template<template<class> concept P, template<class> auto V>
int work(int n){ return P<int> ? V<int>+n : 1; }
int main(){return work<C,Q>(5)!=int(sizeof(int)+5);}

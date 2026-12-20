template<class T> inline int n=5;
template<class T> inline int n<T*> =11;
template<template<class> auto Var> int f(){ Var<int>++;return Var<int>+Var<void*>; }
int main(){ return f<n>()!=17; }

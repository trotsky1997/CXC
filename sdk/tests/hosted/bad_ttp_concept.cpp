template<class T> concept C=true;
template<class T> inline constexpr int X=5;
template<template<class> concept> struct Bad {};
Bad<X> ex;

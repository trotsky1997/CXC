template<class T> struct Type {};
template<template<class> auto V> struct Wrong {};
Wrong<Type> ex;

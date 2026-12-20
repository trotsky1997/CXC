template<template<class> auto V> struct Wrong { static constexpr auto s=V<int,int>; };

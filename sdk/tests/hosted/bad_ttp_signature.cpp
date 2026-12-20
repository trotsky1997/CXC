template<class,class> concept C=true;
template<template<class> concept P> struct Wrong {};
Wrong<C> ex;

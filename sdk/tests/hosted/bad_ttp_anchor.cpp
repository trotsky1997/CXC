template<class T> concept C=true;
template<template<class> class T> struct Wrong {};
Wrong<C> ex;

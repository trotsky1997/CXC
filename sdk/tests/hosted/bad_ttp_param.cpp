template<class T> concept True=true;
template<template<True> concept C> class Wrong {};

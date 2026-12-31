// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
using std::is_convertible;
using Arr=int[3];
using Fn=int();
static_assert(is_convertible<int,long>::value);
static_assert(is_convertible<int,double>::value);
static_assert(is_convertible<int&,const int&>::value);
static_assert(!is_convertible<int&,int&&>::value);
static_assert(is_convertible<int&&,const int&>::value);
static_assert(!is_convertible<const int&,int&>::value);
static_assert(!is_convertible<volatile int&,const int&>::value);
static_assert(is_convertible<int*,void*>::value);
static_assert(is_convertible<int*,const int*>::value);
static_assert(!is_convertible<const int*,int*>::value);
static_assert(!is_convertible<const int*,void*>::value);
static_assert(is_convertible<void,void>::value);
static_assert(is_convertible<const void,volatile void>::value);
static_assert(!is_convertible<void,int>::value);
static_assert(!is_convertible<int,void>::value);
static_assert(is_convertible<Arr,int*>::value);
static_assert(is_convertible<Arr,const int*>::value);
static_assert(is_convertible<Arr&,Arr&>::value);
static_assert(!is_convertible<int*,Arr>::value);
static_assert(is_convertible<Fn,int(*)()>::value);
static_assert(is_convertible<Fn,int(&)()>::value);
static_assert(!is_convertible<int(*)(),Fn>::value);

int conversions=0;
struct ImplicitSource { operator int() const { ++conversions;return 42; } };
struct ExplicitSource { explicit operator int() const; };
struct DeletedSource { operator int() const=delete; };
struct PrivateSource { private: operator int() const; friend struct Probe; };
struct Probe { static constexpr bool allowed=is_convertible<PrivateSource,int>::value; };
struct ImplicitTarget { ImplicitTarget(int); };
struct ExplicitTarget { explicit ExplicitTarget(int); };
struct DeletedTarget { DeletedTarget(int)=delete; };
struct PrivateTarget { private: PrivateTarget(int); };
struct DeletedDestructor { DeletedDestructor(int); ~DeletedDestructor()=delete; };
struct PrivateDestructor { PrivateDestructor(int); private: ~PrivateDestructor(); };
struct Base {};
struct Derived : Base {};
struct PrivateDerived : private Base {};
struct Left : Base {};
struct Right : Base {};
struct Ambiguous : Left,Right {};
struct Abstract { virtual void run()=0; };
struct NonMove { NonMove();NonMove(const NonMove&)=delete;NonMove(NonMove&&)=delete; };
static_assert(is_convertible<ImplicitSource,int>::value);
static_assert(!is_convertible<ExplicitSource,int>::value);
static_assert(!is_convertible<DeletedSource,int>::value);
static_assert(!is_convertible<PrivateSource,int>::value);
static_assert(!Probe::allowed);
static_assert(is_convertible<int,ImplicitTarget>::value);
static_assert(!is_convertible<int,ExplicitTarget>::value);
static_assert(!is_convertible<int,DeletedTarget>::value);
static_assert(!is_convertible<int,PrivateTarget>::value);
static_assert(!is_convertible<int,DeletedDestructor>::value);
static_assert(!is_convertible<int,PrivateDestructor>::value);
static_assert(is_convertible<Derived*,Base*>::value);
static_assert(is_convertible<Derived&,const Base&>::value);
static_assert(!is_convertible<Base*,Derived*>::value);
static_assert(!is_convertible<PrivateDerived*,Base*>::value);
static_assert(!is_convertible<Ambiguous*,Base*>::value);
static_assert(!is_convertible<Abstract,Abstract>::value);
static_assert(!is_convertible<NonMove,NonMove>::value);

// Actual vendor-shaped dependent detector, including unrelated nonesuch.
struct nonesuch { nonesuch()=delete;~nonesuch()=delete;nonesuch(const nonesuch&)=delete; };
template<class Default,class AlwaysVoid,template<class...> class Op,class... Args>
struct detector { using type=Default; };
template<class Default,template<class...> class Op,class... Args>
struct detector<Default,std::void_t<Op<Args...>>,Op,Args...> { using type=Op<Args...>; };
template<template<class...> class Op,class... Args>
using detected_t=typename detector<nonesuch,void,Op,Args...>::type;
template<class To,template<class...> class Op,class... Args>
using is_detected_convertible=std::is_convertible<detected_t<Op,Args...>,To>;
template<class T> using member_type=typename T::type;
struct Detected { using type=int; };
struct Missing {};
static_assert(is_detected_convertible<long,member_type,Detected>::value);
static_assert(!is_detected_convertible<long,member_type,Missing>::value);
int main(){
    if(conversions!=0)return 1;
    ImplicitSource value;
    int result=value;
    if(conversions!=1||result!=42)return 2;
    return 42;
}

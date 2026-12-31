// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
#include <utility>
#include <iterator>
#include <initializer_list>
using std::is_same;
using std::add_lvalue_reference;
struct Incomplete;
union IncompleteUnion;
enum class Scoped:unsigned;
struct Member { int value;int method() const; };
using MemberFn=int(Member::*)() const;
using Fn=int();
using NoexceptFn=int() noexcept;
using ConstFn=int() const;
using VolatileFn=int() volatile;
using RefFn=int() &;
using RRefFn=int() &&;
using CvRefFn=int() const volatile & noexcept;
using Arr=int[3];
using CvArr=const volatile int[2];
using Unknown=int[];
using Row=int[2][3];
static_assert(is_same<add_lvalue_reference<int>::type,int&>::value);
static_assert(is_same<add_lvalue_reference<bool>::type,bool&>::value);
static_assert(is_same<add_lvalue_reference<double>::type,double&>::value);
static_assert(is_same<add_lvalue_reference<const int>::type,const int&>::value);
static_assert(is_same<add_lvalue_reference<volatile int>::type,volatile int&>::value);
static_assert(is_same<add_lvalue_reference<const volatile int>::type,const volatile int&>::value);
static_assert(is_same<add_lvalue_reference<int&>::type,int&>::value);
static_assert(is_same<add_lvalue_reference<int&&>::type,int&>::value);
static_assert(is_same<add_lvalue_reference<const int&>::type,const int&>::value);
static_assert(is_same<add_lvalue_reference<const int&&>::type,const int&>::value);
static_assert(is_same<add_lvalue_reference<volatile int&&>::type,volatile int&>::value);
static_assert(is_same<add_lvalue_reference<const volatile int&&>::type,const volatile int&>::value);
static_assert(is_same<add_lvalue_reference<void>::type,void>::value);
static_assert(is_same<add_lvalue_reference<const void>::type,const void>::value);
static_assert(is_same<add_lvalue_reference<volatile void>::type,volatile void>::value);
static_assert(is_same<add_lvalue_reference<const volatile void>::type,const volatile void>::value);
static_assert(is_same<add_lvalue_reference<Incomplete>::type,Incomplete&>::value);
static_assert(is_same<add_lvalue_reference<const Incomplete>::type,const Incomplete&>::value);
static_assert(is_same<add_lvalue_reference<Incomplete&&>::type,Incomplete&>::value);
static_assert(is_same<add_lvalue_reference<IncompleteUnion>::type,IncompleteUnion&>::value);
static_assert(is_same<add_lvalue_reference<Scoped>::type,Scoped&>::value);
static_assert(is_same<add_lvalue_reference<int*>::type,int*&>::value);
static_assert(is_same<add_lvalue_reference<const int*>::type,const int*&>::value);
static_assert(is_same<add_lvalue_reference<int* const>::type,int* const&>::value);
static_assert(is_same<add_lvalue_reference<int Member::*>::type,int Member::*&>::value);
static_assert(is_same<add_lvalue_reference<MemberFn>::type,MemberFn&>::value);
static_assert(is_same<add_lvalue_reference<decltype(nullptr)>::type,decltype(nullptr)&>::value);
static_assert(is_same<add_lvalue_reference<Arr>::type,Arr&>::value);
static_assert(is_same<add_lvalue_reference<Arr&&>::type,Arr&>::value);
static_assert(is_same<add_lvalue_reference<CvArr>::type,CvArr&>::value);
static_assert(is_same<add_lvalue_reference<Unknown>::type,Unknown&>::value);
static_assert(is_same<add_lvalue_reference<Row>::type,Row&>::value);
static_assert(is_same<add_lvalue_reference<Fn>::type,Fn&>::value);
static_assert(is_same<add_lvalue_reference<Fn&&>::type,Fn&>::value);
static_assert(is_same<add_lvalue_reference<NoexceptFn>::type,NoexceptFn&>::value);
static_assert(is_same<add_lvalue_reference<ConstFn>::type,ConstFn>::value);
static_assert(is_same<add_lvalue_reference<VolatileFn>::type,VolatileFn>::value);
static_assert(is_same<add_lvalue_reference<RefFn>::type,RefFn>::value);
static_assert(is_same<add_lvalue_reference<RRefFn>::type,RRefFn>::value);
static_assert(is_same<add_lvalue_reference<CvRefFn>::type,CvRefFn>::value);

// The actual vendor pattern imports std::begin/end and uses ADL with
// a transformed lvalue. Current selected initializer_list supplies real
// standard begin/end overloads; this tests genuine ADL range functions,
// not a fabricated generic standard range facade.
namespace ranges_fixture {
struct LvalueOnly { int values[2]; };
int* begin(LvalueOnly& range) noexcept { return range.values; }
int* end(LvalueOnly& range) noexcept { return range.values+2; }
struct RvalueOnly { int value; };
int* begin(RvalueOnly&& range) noexcept { return &range.value; }
int* end(RvalueOnly&& range) noexcept { return &range.value+1; }
struct MissingEnd { int value; };
int* begin(MissingEnd& range) noexcept { return &range.value; }
struct MissingBoth {};
}
namespace vendor_shape {
struct nonesuch {};
template<class Default,class AlwaysVoid,template<class...> class Op,class... A>
struct detector { using value_t=std::false_type;using type=Default; };
template<class Default,template<class...> class Op,class... A>
struct detector<Default,std::void_t<Op<A...>>,Op,A...> {
    using value_t=std::true_type;using type=Op<A...>;
};
template<template<class...> class Op,class... A>
using detected_t=typename detector<nonesuch,void,Op,A...>::type;
using std::begin;
using std::end;
template<class... T> using result_of_begin=decltype(begin(std::declval<T>()...));
template<class... T> using result_of_end=decltype(end(std::declval<T>()...));
template<class T,class=void> struct iterator_ok:std::false_type {};
// Vendor's object-pointer iterator branch is selected only for real objects;
// do not instantiate the current limited std::iterator_traits primary for
// its detector fallback type.
template<class T> struct iterator_ok<T*,std::enable_if_t<std::is_object<T>::value>>:
    std::is_same<typename std::iterator_traits<T*>::reference,T&> {};
template<class T> struct is_range {
    using t_ref=typename std::add_lvalue_reference<T>::type;
    using iterator=detected_t<result_of_begin,t_ref>;
    using sentinel=detected_t<result_of_end,t_ref>;
    static constexpr bool value=!std::is_same<iterator,nonesuch>::value&&
        !std::is_same<sentinel,nonesuch>::value&&iterator_ok<iterator>::value;
};
}
using ranges_fixture::LvalueOnly;
using ranges_fixture::RvalueOnly;
using ranges_fixture::MissingEnd;
using ranges_fixture::MissingBoth;
static_assert(vendor_shape::is_range<LvalueOnly>::value);
static_assert(vendor_shape::is_range<LvalueOnly&>::value);
static_assert(vendor_shape::is_range<LvalueOnly&&>::value);
static_assert(!vendor_shape::is_range<const LvalueOnly>::value);
static_assert(!vendor_shape::is_range<RvalueOnly>::value);
static_assert(!vendor_shape::is_range<MissingEnd>::value);
static_assert(!vendor_shape::is_range<MissingBoth>::value);
static_assert(is_same<vendor_shape::is_range<LvalueOnly>::iterator,int*>::value);
static_assert(is_same<vendor_shape::is_range<LvalueOnly>::sentinel,int*>::value);
static_assert(is_same<vendor_shape::is_range<RvalueOnly>::iterator,vendor_shape::nonesuch>::value);
int function_value(){return 23;}
int main(){
    int value=19;
    typename add_lvalue_reference<int&&>::type collapsed=value;
    if(&collapsed!=&value)return 1;
    collapsed=23;
    typename add_lvalue_reference<const int>::type readonly=value;
    if(&readonly!=&value||readonly!=23)return 2;
    LvalueOnly range{{19,0}};
    typename add_lvalue_reference<LvalueOnly&&>::type live=range;
    if(&live!=&range)return 3;
    int* first=begin(live);int* finish=end(live);
    if(first!=range.values||finish-first!=2)return 4;
    first[1]=readonly;
    typename add_lvalue_reference<Fn>::type fn=function_value;
    if(fn()!=23||range.values[1]!=23||value!=23)return 5;
    return range.values[0]+range.values[1];
}

// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
#include <iterator>
#include <cstddef>
using std::is_object;
struct Incomplete;
union IncompleteUnion;
struct Record { int value;int call() const; };
union Value { int x;double y; };
enum Plain { p0 };
enum class Scoped : unsigned { a };
enum class ForwardEnum : unsigned;
using Arr=int[3];
using Matrix=const int[2][3];
using Unbounded=int[];
using Fn=int();
using NoexceptFn=int() noexcept;
using ConstFn=int() const;
using RefFn=int() &;
using CvRefFn=int() const volatile &&;
using MemberObject=int Record::*;
using MemberFunction=int(Record::*)() const;
static_assert(is_object<bool>::value);
static_assert(is_object<char>::value);
static_assert(is_object<const int>::value);
static_assert(is_object<volatile double>::value);
static_assert(is_object<const volatile unsigned long>::value);
static_assert(is_object<decltype(nullptr)>::value);
static_assert(is_object<Incomplete>::value);
static_assert(is_object<const Incomplete>::value);
static_assert(is_object<IncompleteUnion>::value);
static_assert(is_object<Record>::value);
static_assert(is_object<Value>::value);
static_assert(is_object<Plain>::value);
static_assert(is_object<Scoped>::value);
static_assert(is_object<ForwardEnum>::value);
static_assert(is_object<Arr>::value);
static_assert(is_object<Matrix>::value);
static_assert(is_object<Unbounded>::value);
static_assert(is_object<int*>::value);
static_assert(is_object<const int* const>::value);
static_assert(is_object<void*>::value);
static_assert(is_object<Fn*>::value);
static_assert(is_object<MemberObject>::value);
static_assert(is_object<MemberFunction>::value);
static_assert(!is_object<void>::value);
static_assert(!is_object<const void>::value);
static_assert(!is_object<volatile void>::value);
static_assert(!is_object<const volatile void>::value);
static_assert(!is_object<int&>::value);
static_assert(!is_object<const int&&>::value);
static_assert(!is_object<Arr&>::value);
static_assert(!is_object<Incomplete&>::value);
static_assert(!is_object<Fn>::value);
static_assert(!is_object<NoexceptFn>::value);
static_assert(!is_object<ConstFn>::value);
static_assert(!is_object<RefFn>::value);
static_assert(!is_object<CvRefFn>::value);
static_assert(!is_object<Fn&>::value);
static_assert(!is_object<Fn&&>::value);

// The actual vendor shape: only object pointees produce iterator references.
template<class T,class=void> struct iterator_traits {};
template<class T> struct iterator_traits<T*,std::enable_if_t<std::is_object<T>::value>> {
    using iterator_category=std::random_access_iterator_tag;
    using value_type=T;
    using difference_type=std::ptrdiff_t;
    using pointer=T*;
    using reference=T&;
};
template<class T,class=void> struct has_reference:std::false_type {};
template<class T> struct has_reference<T,std::void_t<typename iterator_traits<T>::reference>>:std::true_type {};
static_assert(has_reference<int*>::value);
static_assert(has_reference<const int*>::value);
static_assert(has_reference<Incomplete*>::value);
static_assert(has_reference<Arr*>::value);
static_assert(!has_reference<void*>::value);
static_assert(!has_reference<const void*>::value);
static_assert(!has_reference<Fn*>::value);
static_assert(!has_reference<NoexceptFn*>::value);
static_assert(std::is_same<typename iterator_traits<const int*>::reference,const int&>::value);
static_assert(std::is_same<typename iterator_traits<Arr*>::reference,Arr&>::value);
static_assert(std::is_same<typename iterator_traits<Incomplete*>::value_type,Incomplete>::value);
static_assert(std::is_same<typename iterator_traits<int*>::iterator_category,std::random_access_iterator_tag>::value);

template<class P,std::enable_if_t<has_reference<P>::value,int> =0> int select(P p){
    typename iterator_traits<P>::reference ref=*p;
    return ref;
}
template<class P,std::enable_if_t<!has_reference<P>::value,int> =0> int select(P){return -1;}
int function_value(){return 17;}
int main(){
    int answer=42;
    if(select(static_cast<void*>(&answer))!=-1||select(&function_value)!=-1)return 1;
    return select(&answer);
}

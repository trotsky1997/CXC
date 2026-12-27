// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
using std::is_signed;
using std::is_unsigned;
struct Class {};
struct Convertible { operator int() const; };
struct Incomplete;
union Union { int value; };
enum E : int { e };
enum class Scoped:unsigned { x };
using Fn=int();
using QualifiedFn=int() const &;
using Arr=int[3];
using Unknown=int[];
static_assert(!is_signed<bool>::value&&is_unsigned<bool>::value);
static_assert(is_signed<char>::value==(char(-1)<char(0))&&
              is_unsigned<char>::value==(char(-1)>char(0)));
static_assert(is_signed<signed char>::value&&!is_unsigned<signed char>::value);
static_assert(!is_signed<unsigned char>::value&&is_unsigned<unsigned char>::value);
static_assert(is_signed<wchar_t>::value==(wchar_t(-1)<wchar_t(0))&&
              is_unsigned<wchar_t>::value==(wchar_t(-1)>wchar_t(0)));
static_assert(!is_signed<char8_t>::value&&is_unsigned<char8_t>::value);
static_assert(!is_signed<char16_t>::value&&is_unsigned<char16_t>::value);
static_assert(!is_signed<char32_t>::value&&is_unsigned<char32_t>::value);
static_assert(is_signed<short>::value&&!is_unsigned<short>::value);
static_assert(!is_signed<unsigned short>::value&&is_unsigned<unsigned short>::value);
static_assert(is_signed<int>::value&&!is_unsigned<int>::value);
static_assert(!is_signed<unsigned>::value&&is_unsigned<unsigned>::value);
static_assert(is_signed<long>::value&&!is_unsigned<long>::value);
static_assert(!is_signed<unsigned long>::value&&is_unsigned<unsigned long>::value);
static_assert(is_signed<long long>::value&&!is_unsigned<long long>::value);
static_assert(!is_signed<unsigned long long>::value&&is_unsigned<unsigned long long>::value);
static_assert(is_signed<float>::value&&!is_unsigned<float>::value);
static_assert(is_signed<double>::value&&!is_unsigned<double>::value);
static_assert(is_signed<long double>::value&&!is_unsigned<long double>::value);
static_assert(is_signed<const int>::value&&!is_unsigned<const int>::value);
static_assert(!is_signed<volatile unsigned>::value&&is_unsigned<volatile unsigned>::value);
static_assert(is_signed<const volatile long>::value&&!is_unsigned<const volatile long>::value);
static_assert(!is_signed<const bool>::value&&is_unsigned<const bool>::value);
static_assert(is_signed<const char>::value==is_signed<char>::value&&
              is_unsigned<volatile char>::value==is_unsigned<char>::value);
static_assert(is_signed<const volatile wchar_t>::value==is_signed<wchar_t>::value&&
              is_unsigned<const wchar_t>::value==is_unsigned<wchar_t>::value);
static_assert(!is_signed<const volatile char16_t>::value&&is_unsigned<const volatile char16_t>::value);
static_assert(is_signed<const volatile double>::value&&!is_unsigned<const volatile double>::value);
static_assert(!is_signed<void>::value&&!is_unsigned<void>::value);
static_assert(!is_signed<const void>::value&&!is_unsigned<const void>::value);
static_assert(!is_signed<E>::value&&!is_unsigned<E>::value);
static_assert(!is_signed<Scoped>::value&&!is_unsigned<Scoped>::value);
static_assert(!is_signed<const Scoped>::value&&!is_unsigned<const Scoped>::value);
static_assert(!is_signed<Class>::value&&!is_unsigned<Class>::value);
static_assert(!is_signed<Convertible>::value&&!is_unsigned<Convertible>::value);
static_assert(!is_signed<Incomplete>::value&&!is_unsigned<Incomplete>::value);
static_assert(!is_signed<Union>::value&&!is_unsigned<Union>::value);
static_assert(!is_signed<int*>::value&&!is_unsigned<int*>::value);
static_assert(!is_signed<const int*>::value&&!is_unsigned<const int*>::value);
static_assert(!is_signed<int Class::*>::value&&!is_unsigned<int Class::*>::value);
static_assert(!is_signed<int&>::value&&!is_unsigned<int&>::value);
static_assert(!is_signed<const int&&>::value&&!is_unsigned<const int&&>::value);
static_assert(!is_signed<Arr>::value&&!is_unsigned<Arr>::value);
static_assert(!is_signed<Unknown>::value&&!is_unsigned<Unknown>::value);
static_assert(!is_signed<Fn>::value&&!is_unsigned<Fn>::value);
static_assert(!is_signed<QualifiedFn>::value&&!is_unsigned<QualifiedFn>::value);
static_assert(!is_signed<Fn&>::value&&!is_unsigned<Fn&>::value);
static_assert(!is_signed<decltype(nullptr)>::value&&!is_unsigned<decltype(nullptr)>::value);

// The exact current vendor conjunction and size/signedness selection.
// Do not add a fictitious common_type or general range arithmetic.
namespace vendor_shape {
template<class...> struct conjunction:std::true_type{};
template<class B> struct conjunction<B>:B{};
template<class B,class... Rest> struct conjunction<B,Rest...>:
    std::conditional<static_cast<bool>(B::value),conjunction<Rest...>,B>::type{};
template<class... T> using all_integral=conjunction<std::is_integral<T>...>;
template<class... T> using all_signed=conjunction<std::is_signed<T>...>;
template<class... T> using all_unsigned=conjunction<std::is_unsigned<T>...>;
template<class... T> using same_sign=std::integral_constant<bool,
    all_signed<T...>::value||all_unsigned<T...>::value>;
template<class Of,class T> using never_out_of_range=std::integral_constant<bool,
    (std::is_signed<Of>::value&&(sizeof(T)<sizeof(Of)))||
    (same_sign<Of,T>::value&&sizeof(Of)==sizeof(T))>;
}
static_assert(vendor_shape::all_signed<short,int,long long>::value);
static_assert(vendor_shape::all_unsigned<bool,unsigned char,unsigned>::value);
static_assert(!vendor_shape::all_signed<int,unsigned>::value);
static_assert(!vendor_shape::all_unsigned<int,unsigned>::value);
static_assert(vendor_shape::same_sign<int,long>::value);
static_assert(vendor_shape::same_sign<unsigned,unsigned long>::value);
static_assert(!vendor_shape::same_sign<int,unsigned>::value);
static_assert(!vendor_shape::same_sign<Class,Class>::value);
static_assert(vendor_shape::all_integral<int,unsigned>::value);
static_assert(!vendor_shape::all_integral<int,double>::value);
static_assert(vendor_shape::never_out_of_range<long long,int>::value);
static_assert(vendor_shape::never_out_of_range<long long,unsigned>::value);
static_assert(vendor_shape::never_out_of_range<int,int>::value);
static_assert(vendor_shape::never_out_of_range<unsigned,unsigned>::value);
static_assert(!vendor_shape::never_out_of_range<unsigned,int>::value);
static_assert(!vendor_shape::never_out_of_range<int,unsigned>::value);
static_assert(!vendor_shape::never_out_of_range<unsigned long long,int>::value);
int signed_calls=0,unsigned_calls=0,other_calls=0;
template<class T> int select(T value) {
    if constexpr(std::is_signed<T>::value) {++signed_calls;return value<0?19:0;}
    else if constexpr(std::is_unsigned<T>::value) {++unsigned_calls;return value>0?23:0;}
    else {++other_calls;return -1;}
}
int main(){
    if(signed_calls||unsigned_calls||other_calls)return 1;
    const int a=select(-7),b=select(7u);
    if(a!=19||b!=23||select(-1.25)!=19||select(true)!=23||select(Scoped::x)!=-1)return 2;
    if(signed_calls!=2||unsigned_calls!=2||other_calls!=1)return 3;
    return a+b;
}

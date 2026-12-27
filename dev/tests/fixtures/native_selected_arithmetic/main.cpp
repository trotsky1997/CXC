// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
using std::is_arithmetic;
using std::is_floating_point;
struct Incomplete;
struct Type {};
struct Convertible { operator double() const; };
union Union { int value; };
enum Plain:int { plain };
enum class Scoped:unsigned { scoped };
using Arr=int[3];
using Unknown=int[];
using Fn=int();
using QualifiedFn=int() const &;
static_assert(is_arithmetic<bool>::value&&!is_floating_point<bool>::value);
static_assert(is_arithmetic<char>::value&&!is_floating_point<char>::value);
static_assert(is_arithmetic<signed char>::value&&!is_floating_point<signed char>::value);
static_assert(is_arithmetic<unsigned char>::value&&!is_floating_point<unsigned char>::value);
static_assert(is_arithmetic<wchar_t>::value&&!is_floating_point<wchar_t>::value);
static_assert(is_arithmetic<char8_t>::value&&!is_floating_point<char8_t>::value);
static_assert(is_arithmetic<char16_t>::value&&!is_floating_point<char16_t>::value);
static_assert(is_arithmetic<char32_t>::value&&!is_floating_point<char32_t>::value);
static_assert(is_arithmetic<short>::value&&!is_floating_point<short>::value);
static_assert(is_arithmetic<unsigned short>::value&&!is_floating_point<unsigned short>::value);
static_assert(is_arithmetic<int>::value&&!is_floating_point<int>::value);
static_assert(is_arithmetic<unsigned>::value&&!is_floating_point<unsigned>::value);
static_assert(is_arithmetic<long>::value&&!is_floating_point<long>::value);
static_assert(is_arithmetic<unsigned long>::value&&!is_floating_point<unsigned long>::value);
static_assert(is_arithmetic<long long>::value&&!is_floating_point<long long>::value);
static_assert(is_arithmetic<unsigned long long>::value&&!is_floating_point<unsigned long long>::value);
static_assert(is_arithmetic<float>::value&&is_floating_point<float>::value);
static_assert(is_arithmetic<double>::value&&is_floating_point<double>::value);
static_assert(is_arithmetic<long double>::value&&is_floating_point<long double>::value);
static_assert(is_arithmetic<const bool>::value&&!is_floating_point<const bool>::value);
static_assert(is_arithmetic<volatile short>::value&&!is_floating_point<volatile short>::value);
static_assert(is_arithmetic<const volatile unsigned long long>::value&&!is_floating_point<const volatile unsigned long long>::value);
static_assert(is_arithmetic<const float>::value&&is_floating_point<const float>::value);
static_assert(is_arithmetic<volatile double>::value&&is_floating_point<volatile double>::value);
static_assert(is_arithmetic<const volatile long double>::value&&is_floating_point<const volatile long double>::value);
static_assert(!is_arithmetic<Plain>::value&&!is_floating_point<Plain>::value);
static_assert(!is_arithmetic<Scoped>::value&&!is_floating_point<Scoped>::value);
static_assert(!is_arithmetic<const Scoped>::value&&!is_floating_point<const Scoped>::value);
static_assert(!is_arithmetic<Type>::value&&!is_floating_point<Type>::value);
static_assert(!is_arithmetic<Convertible>::value&&!is_floating_point<Convertible>::value);
static_assert(!is_arithmetic<Incomplete>::value&&!is_floating_point<Incomplete>::value);
static_assert(!is_arithmetic<Union>::value&&!is_floating_point<Union>::value);
static_assert(!is_arithmetic<int*>::value&&!is_floating_point<int*>::value);
static_assert(!is_arithmetic<Arr*>::value&&!is_floating_point<Arr*>::value);
static_assert(!is_arithmetic<Fn*>::value&&!is_floating_point<Fn*>::value);
static_assert(!is_arithmetic<int Type::*>::value&&!is_floating_point<int Type::*>::value);
static_assert(!is_arithmetic<int&>::value&&!is_floating_point<int&>::value);
static_assert(!is_arithmetic<double&&>::value&&!is_floating_point<double&&>::value);
static_assert(!is_arithmetic<Arr>::value&&!is_floating_point<Arr>::value);
static_assert(!is_arithmetic<Unknown>::value&&!is_floating_point<Unknown>::value);
static_assert(!is_arithmetic<const Arr>::value&&!is_floating_point<const Arr>::value);
static_assert(!is_arithmetic<Fn>::value&&!is_floating_point<Fn>::value);
static_assert(!is_arithmetic<QualifiedFn>::value&&!is_floating_point<QualifiedFn>::value);
static_assert(!is_arithmetic<void>::value&&!is_floating_point<void>::value);
static_assert(!is_arithmetic<const volatile void>::value&&!is_floating_point<const volatile void>::value);
static_assert(!is_arithmetic<decltype(nullptr)>::value&&!is_floating_point<decltype(nullptr)>::value);
static_assert(is_arithmetic<short>::value==(std::is_integral<short>::value||is_floating_point<short>::value));
static_assert(is_arithmetic<const double>::value==(std::is_integral<const double>::value||is_floating_point<const double>::value));

// Exact vendor category restrictions for arithmetic input (JSON4859 and
// 5193) and floating output (JSON5969). Real enable_if overload selection,
// not a mock JSON parse implementation.
namespace vendor_shape {
struct NumberTypes {
    using boolean_t=bool;
    using number_integer_t=long long;
    using number_unsigned_t=unsigned long long;
    using number_float_t=double;
};
template<class J,class T> using arithmetic_input=std::bool_constant<
    std::is_arithmetic<T>::value&&!std::is_same<T,typename J::boolean_t>::value>;
template<class J,class T> using other_arithmetic_input=std::bool_constant<
    std::is_arithmetic<T>::value&&
    !std::is_same<T,typename J::number_unsigned_t>::value&&
    !std::is_same<T,typename J::number_integer_t>::value&&
    !std::is_same<T,typename J::number_float_t>::value&&
    !std::is_same<T,typename J::boolean_t>::value>;
int arithmetic_calls=0,floating_calls=0;
template<class J,class T,typename std::enable_if<arithmetic_input<J,T>::value,int>::type=0>
int arithmetic_value(T value){++arithmetic_calls;return static_cast<int>(value);}
template<class T,typename std::enable_if<std::is_floating_point<T>::value,int>::type=0>
int number_value(T value){++floating_calls;return static_cast<int>(value);}
}
using J=vendor_shape::NumberTypes;
static_assert(vendor_shape::arithmetic_input<J,int>::value);
static_assert(vendor_shape::arithmetic_input<J,unsigned long long>::value);
static_assert(vendor_shape::arithmetic_input<J,double>::value);
static_assert(!vendor_shape::arithmetic_input<J,bool>::value);
static_assert(!vendor_shape::arithmetic_input<J,Plain>::value);
static_assert(!vendor_shape::arithmetic_input<J,Convertible>::value);
static_assert(vendor_shape::other_arithmetic_input<J,short>::value);
static_assert(vendor_shape::other_arithmetic_input<J,float>::value);
static_assert(vendor_shape::other_arithmetic_input<J,long double>::value);
static_assert(!vendor_shape::other_arithmetic_input<J,long long>::value);
static_assert(!vendor_shape::other_arithmetic_input<J,unsigned long long>::value);
static_assert(!vendor_shape::other_arithmetic_input<J,double>::value);
static_assert(!vendor_shape::other_arithmetic_input<J,bool>::value);
static_assert(!vendor_shape::other_arithmetic_input<J,Convertible>::value);
int main(){
    if(vendor_shape::arithmetic_calls||vendor_shape::floating_calls)return 1;
    const int a=vendor_shape::arithmetic_value<J>(19);
    const int b=vendor_shape::number_value(23.75);
    if(a!=19||b!=23||vendor_shape::arithmetic_value<J>(-7.5f)!=-7||
       vendor_shape::number_value(-1.25f)!=-1)return 2;
    if(vendor_shape::arithmetic_calls!=2||vendor_shape::floating_calls!=2)return 3;
    return a+b;
}

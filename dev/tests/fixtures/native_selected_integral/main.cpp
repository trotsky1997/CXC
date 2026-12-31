// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
#include <limits>
#include <cstddef>
using std::is_integral;
using std::is_integral_v;
struct Class {};
struct Convertible { operator int() const; };
struct Incomplete;
union Union { int value; };
enum E : int { e };
enum class Scoped:unsigned { x };
using Fn=int();
using NoexceptFn=int() noexcept;
using QualifiedFn=int() const &;
using Arr=int[3];
using Unknown=int[];
static_assert(is_integral<bool>::value&&is_integral_v<bool>);
static_assert(is_integral<char>::value&&is_integral_v<char>);
static_assert(is_integral<signed char>::value&&is_integral_v<signed char>);
static_assert(is_integral<unsigned char>::value&&is_integral_v<unsigned char>);
static_assert(is_integral<wchar_t>::value&&is_integral_v<wchar_t>);
static_assert(is_integral<char8_t>::value&&is_integral_v<char8_t>);
static_assert(is_integral<char16_t>::value&&is_integral_v<char16_t>);
static_assert(is_integral<char32_t>::value&&is_integral_v<char32_t>);
static_assert(is_integral<short>::value&&is_integral_v<short>);
static_assert(is_integral<unsigned short>::value&&is_integral_v<unsigned short>);
static_assert(is_integral<int>::value&&is_integral_v<int>);
static_assert(is_integral<unsigned>::value&&is_integral_v<unsigned>);
static_assert(is_integral<long>::value&&is_integral_v<long>);
static_assert(is_integral<unsigned long>::value&&is_integral_v<unsigned long>);
static_assert(is_integral<long long>::value&&is_integral_v<long long>);
static_assert(is_integral<unsigned long long>::value&&is_integral_v<unsigned long long>);
static_assert(is_integral<const int>::value&&is_integral_v<const int>);
static_assert(is_integral<volatile unsigned>::value&&is_integral_v<volatile unsigned>);
static_assert(is_integral<const volatile long>::value&&is_integral_v<const volatile long>);
static_assert(is_integral<const bool>::value&&is_integral_v<const bool>);
static_assert(is_integral<const volatile char8_t>::value&&is_integral_v<const volatile char8_t>);
static_assert(is_integral<volatile char16_t>::value&&is_integral_v<volatile char16_t>);
static_assert(is_integral<const wchar_t>::value&&is_integral_v<const wchar_t>);
static_assert(!is_integral<float>::value&&!is_integral_v<float>);
static_assert(!is_integral<double>::value&&!is_integral_v<double>);
static_assert(!is_integral<long double>::value&&!is_integral_v<long double>);
static_assert(!is_integral<const volatile double>::value&&!is_integral_v<const volatile double>);
static_assert(!is_integral<void>::value&&!is_integral_v<void>);
static_assert(!is_integral<const void>::value&&!is_integral_v<const void>);
static_assert(!is_integral<E>::value&&!is_integral_v<E>);
static_assert(!is_integral<Scoped>::value&&!is_integral_v<Scoped>);
static_assert(!is_integral<const Scoped>::value&&!is_integral_v<const Scoped>);
static_assert(!is_integral<Class>::value&&!is_integral_v<Class>);
static_assert(!is_integral<Convertible>::value&&!is_integral_v<Convertible>);
static_assert(!is_integral<Union>::value&&!is_integral_v<Union>);
static_assert(!is_integral<Incomplete>::value&&!is_integral_v<Incomplete>);
static_assert(!is_integral<int*>::value&&!is_integral_v<int*>);
static_assert(!is_integral<const int*>::value&&!is_integral_v<const int*>);
static_assert(!is_integral<int* const>::value&&!is_integral_v<int* const>);
static_assert(!is_integral<int&>::value&&!is_integral_v<int&>);
static_assert(!is_integral<const int&&>::value&&!is_integral_v<const int&&>);
static_assert(!is_integral<Arr>::value&&!is_integral_v<Arr>);
static_assert(!is_integral<Unknown>::value&&!is_integral_v<Unknown>);
static_assert(!is_integral<Fn>::value&&!is_integral_v<Fn>);
static_assert(!is_integral<NoexceptFn>::value&&!is_integral_v<NoexceptFn>);
static_assert(!is_integral<QualifiedFn>::value&&!is_integral_v<QualifiedFn>);
static_assert(!is_integral<Fn&>::value&&!is_integral_v<Fn&>);
static_assert(!is_integral<int Class::*>::value&&!is_integral_v<int Class::*>);
static_assert(!is_integral<decltype(nullptr)>::value&&!is_integral_v<decltype(nullptr)>);
enum class ByteCategoryProbe:unsigned char { value };
static_assert(!is_integral<ByteCategoryProbe>::value&&!is_integral_v<ByteCategoryProbe>);

// Actual vendor integer compatibility condition: integral category is
// necessary but not sufficient; bool excluded, real signedness checked.
namespace vendor_shape {
template<class Real,class Compatible,class=void> struct integer_compatible:std::false_type {};
template<class Real,class Compatible>
struct integer_compatible<Real,Compatible,std::enable_if_t<
    std::is_integral<Real>::value&&std::is_integral<Compatible>::value&&
    !std::is_same<bool,Compatible>::value>> {
    using RealLimits=std::numeric_limits<Real>;
    using CompatibleLimits=std::numeric_limits<Compatible>;
    static constexpr bool value=std::is_constructible<Real,Compatible>::value&&
        CompatibleLimits::is_integer&&RealLimits::is_signed==CompatibleLimits::is_signed;
};
}
static_assert(vendor_shape::integer_compatible<long long,int>::value);
static_assert(vendor_shape::integer_compatible<unsigned long long,unsigned>::value);
static_assert(vendor_shape::integer_compatible<int,short>::value);
static_assert(!vendor_shape::integer_compatible<int,unsigned>::value);
static_assert(!vendor_shape::integer_compatible<unsigned,int>::value);
static_assert(!vendor_shape::integer_compatible<int,bool>::value);
static_assert(!vendor_shape::integer_compatible<int,double>::value);
static_assert(!vendor_shape::integer_compatible<double,int>::value);
static_assert(!vendor_shape::integer_compatible<int,E>::value);
static_assert(!vendor_shape::integer_compatible<int,Convertible>::value);
int integral_calls=0,other_calls=0;
template<class T> int select(T value) {
    if constexpr(std::is_integral_v<T>) {++integral_calls;return static_cast<int>(value);}
    else {++other_calls;return -1;}
}
int main(){
    if(integral_calls||other_calls)return 1;
    if(select(19)!=19||select(23u)!=23||select(1.25)!=-1||select(Scoped::x)!=-1)return 2;
    if(integral_calls!=2||other_calls!=2)return 3;
    return select(42);
}

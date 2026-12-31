// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
using std::is_enum;
using std::underlying_type;
using std::is_same;
enum UnfixedPositive { p0=0,p42=42 };
enum UnfixedNegative { n42=-42,n23=23 };
enum FixedSigned:signed char { fs_min=-128,fs_max=127 };
enum FixedUnsigned:unsigned short { fu_min=0,fu_max=65535 };
enum class ScopedDefault { negative=-19,positive=23 };
enum class ScopedSigned:long long { negative=-9223372036854775807LL-1,positive=19 };
enum class ScopedUnsigned:unsigned long long { zero=0,high=18446744073709551615ULL };
enum class Opaque:unsigned int;
struct Incomplete;
struct Type {};
struct Convertible { operator int() const; };
union Union { int value; };
using Arr=FixedUnsigned[2];
using Fn=ScopedDefault();
using QualifiedFn=int() const &;
static_assert(is_enum<UnfixedPositive>::value);
static_assert(is_enum<UnfixedNegative>::value);
static_assert(is_enum<FixedSigned>::value);
static_assert(is_enum<FixedUnsigned>::value);
static_assert(is_enum<ScopedDefault>::value);
static_assert(is_enum<ScopedSigned>::value);
static_assert(is_enum<ScopedUnsigned>::value);
static_assert(is_enum<Opaque>::value);
static_assert(is_enum<const FixedSigned>::value);
static_assert(is_enum<volatile ScopedUnsigned>::value);
static_assert(is_enum<const volatile ScopedDefault>::value);
static_assert(!is_enum<bool>::value);
static_assert(!is_enum<char>::value);
static_assert(!is_enum<int>::value);
static_assert(!is_enum<double>::value);
static_assert(!is_enum<const int>::value);
static_assert(!is_enum<Incomplete>::value);
static_assert(!is_enum<Type>::value);
static_assert(!is_enum<Convertible>::value);
static_assert(!is_enum<Union>::value);
static_assert(!is_enum<FixedSigned*>::value);
static_assert(!is_enum<ScopedUnsigned&>::value);
static_assert(!is_enum<const ScopedDefault&&>::value);
static_assert(!is_enum<Arr>::value);
static_assert(!is_enum<Fn>::value);
static_assert(!is_enum<QualifiedFn>::value);
static_assert(!is_enum<Fn*>::value);
static_assert(!is_enum<int Type::*>::value);
static_assert(!is_enum<void>::value);
static_assert(!is_enum<decltype(nullptr)>::value);
// Current actual Linux x64 nonfixed underlying type choices match the
// existing compiler semantic transform, distinct from promotion type.
static_assert(is_same<underlying_type<UnfixedPositive>::type,unsigned int>::value);
static_assert(is_same<underlying_type<UnfixedNegative>::type,int>::value);
static_assert(is_same<underlying_type<FixedSigned>::type,signed char>::value);
static_assert(is_same<underlying_type<FixedUnsigned>::type,unsigned short>::value);
static_assert(is_same<underlying_type<ScopedDefault>::type,int>::value);
static_assert(is_same<underlying_type<ScopedSigned>::type,long long>::value);
static_assert(is_same<underlying_type<ScopedUnsigned>::type,unsigned long long>::value);
static_assert(is_same<underlying_type<Opaque>::type,unsigned int>::value);
static_assert(is_same<underlying_type<const FixedSigned>::type,signed char>::value);
static_assert(is_same<underlying_type<volatile FixedUnsigned>::type,unsigned short>::value);
static_assert(is_same<underlying_type<const volatile ScopedDefault>::type,int>::value);
template<class T,class=void> struct has_underlying:std::false_type{};
template<class T> struct has_underlying<T,std::void_t<typename std::underlying_type<T>::type>>:std::true_type{};
static_assert(has_underlying<ScopedDefault>::value);
static_assert(has_underlying<const ScopedUnsigned>::value);
static_assert(has_underlying<Opaque>::value);
static_assert(!has_underlying<bool>::value);
static_assert(!has_underlying<int>::value);
static_assert(!has_underlying<double>::value);
static_assert(!has_underlying<void>::value);
static_assert(!has_underlying<Type>::value);
static_assert(!has_underlying<Incomplete>::value);
static_assert(!has_underlying<Convertible>::value);
static_assert(!has_underlying<Union>::value);
static_assert(!has_underlying<FixedSigned*>::value);
static_assert(!has_underlying<ScopedUnsigned&>::value);
static_assert(!has_underlying<Arr>::value);
static_assert(!has_underlying<Fn>::value);
static_assert(!has_underlying<QualifiedFn>::value);
static_assert(!has_underlying<int Type::*>::value);
static_assert(!has_underlying<decltype(nullptr)>::value);

// Exact vendor enum overload restrictions and signed/unsigned underlying
// value branch (JSON4951/4954/5991/5994), not a fake JSON parser.
namespace vendor_shape {
int signed_calls=0,unsigned_calls=0,decode_calls=0;
template<class E,typename std::enable_if<std::is_enum<E>::value,int>::type=0>
typename std::underlying_type<E>::type encode(E e){
    using U=typename std::underlying_type<E>::type;
    if constexpr(std::is_unsigned<U>::value)++unsigned_calls;
    else ++signed_calls;
    return static_cast<U>(e);
}
template<class E,typename std::enable_if<std::is_enum<E>::value,int>::type=0>
E decode(typename std::underlying_type<E>::type value){
    ++decode_calls;
    return static_cast<E>(value);
}
}
int main(){
    using namespace vendor_shape;
    if(signed_calls||unsigned_calls||decode_calls)return 1;
    const auto s=encode(ScopedSigned::negative);
    const auto u=encode(ScopedUnsigned::high);
    if(s!=-9223372036854775807LL-1||u!=18446744073709551615ULL)return 2;
    if(decode<ScopedSigned>(s)!=ScopedSigned::negative||
       decode<ScopedUnsigned>(u)!=ScopedUnsigned::high)return 3;
    const auto narrow_signed=encode(fs_min);
    const auto narrow_unsigned=encode(fu_max);
    if(narrow_signed!=-128||narrow_unsigned!=65535)return 4;
    if(decode<FixedSigned>(narrow_signed)!=fs_min||
       decode<FixedUnsigned>(narrow_unsigned)!=fu_max)return 5;
    if(signed_calls!=2||unsigned_calls!=2||decode_calls!=4)return 6;
    return 42;
}

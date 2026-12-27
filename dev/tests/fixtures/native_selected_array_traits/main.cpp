// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
using std::is_array;
using std::remove_extent;
using std::is_same;
struct Incomplete;
struct Object {};
union Union { int value; };
enum class Enum:unsigned { x };
using Fn=int();
using QualifiedFn=int() const &;
using Arr=int[3];
using Unknown=int[];
using Grid=int[2][3];
using UnknownGrid=int[][3];
using ConstGrid=const int[2][3];
using CvUnknown=const volatile char[];
using IncompleteArr=Incomplete[];
using PtrArray=char*[3];
static_assert(is_array<Arr>::value);
static_assert(is_array<Unknown>::value);
static_assert(is_array<Grid>::value);
static_assert(is_array<UnknownGrid>::value);
static_assert(is_array<ConstGrid>::value);
static_assert(is_array<CvUnknown>::value);
static_assert(is_array<const volatile Arr>::value);
static_assert(is_array<IncompleteArr>::value);
static_assert(is_array<PtrArray>::value);
static_assert(!is_array<char>::value);
static_assert(!is_array<const char>::value);
static_assert(!is_array<char*>::value);
static_assert(!is_array<char*const>::value);
static_assert(!is_array<Arr*>::value);
static_assert(!is_array<Arr&>::value);
static_assert(!is_array<Arr&&>::value);
static_assert(!is_array<Unknown&>::value);
static_assert(!is_array<Fn>::value);
static_assert(!is_array<QualifiedFn>::value);
static_assert(!is_array<Fn*>::value);
static_assert(!is_array<Fn&>::value);
static_assert(!is_array<void>::value);
static_assert(!is_array<const volatile void>::value);
static_assert(!is_array<Incomplete>::value);
static_assert(!is_array<Object>::value);
static_assert(!is_array<Union>::value);
static_assert(!is_array<Enum>::value);
static_assert(!is_array<int Object::*>::value);
static_assert(!is_array<decltype(nullptr)>::value);
static_assert(is_same<remove_extent<Arr>::type,int>::value);
static_assert(is_same<remove_extent<Unknown>::type,int>::value);
static_assert(is_same<remove_extent<Grid>::type,Arr>::value);
static_assert(is_same<remove_extent<UnknownGrid>::type,Arr>::value);
static_assert(is_same<remove_extent<ConstGrid>::type,const int[3]>::value);
static_assert(is_same<remove_extent<CvUnknown>::type,const volatile char>::value);
static_assert(is_same<remove_extent<const volatile Arr>::type,const volatile int>::value);
static_assert(is_same<remove_extent<IncompleteArr>::type,Incomplete>::value);
static_assert(is_same<remove_extent<PtrArray>::type,char*>::value);
static_assert(is_same<remove_extent<char>::type,char>::value);
static_assert(is_same<remove_extent<const char>::type,const char>::value);
static_assert(is_same<remove_extent<char*const>::type,char*const>::value);
static_assert(is_same<remove_extent<Arr*>::type,Arr*>::value);
static_assert(is_same<remove_extent<Arr&>::type,Arr&>::value);
static_assert(is_same<remove_extent<Arr&&>::type,Arr&&>::value);
static_assert(is_same<remove_extent<Unknown&>::type,Unknown&>::value);
static_assert(is_same<remove_extent<Fn>::type,Fn>::value);
static_assert(is_same<remove_extent<QualifiedFn>::type,QualifiedFn>::value);
static_assert(is_same<remove_extent<Fn*>::type,Fn*>::value);
static_assert(is_same<remove_extent<Fn&>::type,Fn&>::value);
static_assert(is_same<remove_extent<const volatile void>::type,const volatile void>::value);
static_assert(is_same<remove_extent<Incomplete>::type,Incomplete>::value);
static_assert(is_same<remove_extent<Object>::type,Object>::value);
static_assert(is_same<remove_extent<Union>::type,Union>::value);
static_assert(is_same<remove_extent<Enum>::type,Enum>::value);
static_assert(is_same<remove_extent<int Object::*>::type,int Object::*>::value);
static_assert(is_same<remove_extent<decltype(nullptr)>::type,decltype(nullptr)>::value);

// Exact vendor category path, JSON4300-4306, and its uncvref wrapper.
namespace vendor_shape {
template<class T> constexpr bool is_c_string() {
    using TUnExt=typename std::remove_extent<T>::type;
    using TUnCVExt=typename std::remove_cv<TUnExt>::type;
    using TUnPtr=typename std::remove_pointer<T>::type;
    using TUnCVPtr=typename std::remove_cv<TUnPtr>::type;
    return (std::is_array<T>::value&&std::is_same<TUnCVExt,char>::value)||
           (std::is_pointer<T>::value&&std::is_same<TUnCVPtr,char>::value);
}
template<class T> struct c_string:std::bool_constant<is_c_string<T>()>{};
template<class T> using c_string_uncvref=c_string<typename std::remove_cvref<T>::type>;

// Exact one-byte input_adapter eligibility from JSON6947-6951. Exercise
// the condition only, not the JSON parse body or a fake parser.
template<class CharT> struct byte_pointer:std::bool_constant<
    std::is_pointer<CharT>::value&&!std::is_array<CharT>::value&&
    std::is_integral<typename std::remove_pointer<CharT>::type>::value&&
    sizeof(typename std::remove_pointer<CharT>::type)==1>{};
template<class CharT,typename std::enable_if<byte_pointer<CharT>::value,int>::type=0>
int first_byte(CharT b) {return static_cast<unsigned char>(*b);}
}
using C=char[3];
static_assert(vendor_shape::c_string<C>::value);
static_assert(vendor_shape::c_string<const volatile char[]>::value);
static_assert(vendor_shape::c_string<const char*>::value);
static_assert(vendor_shape::c_string<volatile char*const>::value);
static_assert(vendor_shape::c_string_uncvref<const C&>::value);
static_assert(vendor_shape::c_string_uncvref<char*const&>::value);
static_assert(!vendor_shape::c_string<char>::value);
static_assert(!vendor_shape::c_string<signed char[3]>::value);
static_assert(!vendor_shape::c_string<unsigned char*>::value);
static_assert(!vendor_shape::c_string<char[2][3]>::value);
static_assert(!vendor_shape::c_string<C*>::value);
static_assert(!vendor_shape::c_string<C&>::value);
static_assert(vendor_shape::byte_pointer<char*>::value);
static_assert(vendor_shape::byte_pointer<const signed char*>::value);
static_assert(vendor_shape::byte_pointer<unsigned char*>::value);
static_assert(!vendor_shape::byte_pointer<char[3]>::value);
static_assert(!vendor_shape::byte_pointer<char>::value);
static_assert(!vendor_shape::byte_pointer<int*>::value);
static_assert(!vendor_shape::byte_pointer<char**>::value);

int evaluations=0;
int count_byte(int v){++evaluations;return v;}
int main(){
    if(evaluations)return 1;
    char owner[3]={'a','b','c'};
    using Element=typename std::remove_extent<decltype(owner)>::type;
    Element& element=owner[1];
    if(&element!=&owner[1]||element!='b')return 2;
    element='*';
    if(owner[1]!='*'||evaluations)return 3;
    const unsigned char bytes[2]={0xff,0};
    if(count_byte(vendor_shape::first_byte(owner+1))!=42||
       count_byte(vendor_shape::first_byte(bytes))!=255||evaluations!=2)return 4;
    return owner[1];
}

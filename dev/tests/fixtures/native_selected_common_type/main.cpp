// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
#include <limits>
using std::common_type;
using std::is_same;
static_assert(is_same<common_type<bool,bool>::type,bool>::value);
static_assert(is_same<common_type<char,char>::type,char>::value);
static_assert(is_same<common_type<signed char,signed char>::type,signed char>::value);
static_assert(is_same<common_type<unsigned char,unsigned char>::type,unsigned char>::value);
static_assert(is_same<common_type<short,short>::type,short>::value);
static_assert(is_same<common_type<unsigned short,unsigned short>::type,unsigned short>::value);
static_assert(is_same<common_type<wchar_t,wchar_t>::type,wchar_t>::value);
static_assert(is_same<common_type<char8_t,char8_t>::type,char8_t>::value);
static_assert(is_same<common_type<char16_t,char16_t>::type,char16_t>::value);
static_assert(is_same<common_type<char32_t,char32_t>::type,char32_t>::value);
static_assert(is_same<common_type<int,int>::type,int>::value);
static_assert(is_same<common_type<unsigned,unsigned>::type,unsigned>::value);
static_assert(is_same<common_type<long,long>::type,long>::value);
static_assert(is_same<common_type<unsigned long,unsigned long>::type,unsigned long>::value);
static_assert(is_same<common_type<long long,long long>::type,long long>::value);
static_assert(is_same<common_type<unsigned long long,unsigned long long>::type,unsigned long long>::value);
static_assert(is_same<common_type<signed char,unsigned char>::type,int>::value);
static_assert(is_same<common_type<bool,char>::type,int>::value);
static_assert(is_same<common_type<short,unsigned short>::type,int>::value);
static_assert(is_same<common_type<char8_t,short>::type,int>::value);
static_assert(is_same<common_type<char16_t,unsigned char>::type,int>::value);
static_assert(is_same<common_type<int,unsigned>::type,unsigned>::value);
static_assert(is_same<common_type<unsigned,int>::type,unsigned>::value);
static_assert(is_same<common_type<long,int>::type,long>::value);
static_assert(is_same<common_type<long,unsigned>::type,long>::value);
static_assert(is_same<common_type<unsigned,long>::type,long>::value);
static_assert(is_same<common_type<long,unsigned long>::type,unsigned long>::value);
static_assert(is_same<common_type<long long,unsigned>::type,long long>::value);
static_assert(is_same<common_type<unsigned long,long long>::type,unsigned long long>::value);
static_assert(is_same<common_type<long long,unsigned long long>::type,unsigned long long>::value);
static_assert(is_same<common_type<short,unsigned long long>::type,unsigned long long>::value);
static_assert(is_same<common_type<const short,volatile short>::type,short>::value);
static_assert(is_same<common_type<const int&,volatile int&&>::type,int>::value);
static_assert(is_same<common_type<const unsigned&,int&&>::type,unsigned>::value);
static_assert(is_same<common_type<long&,const unsigned&&>::type,long>::value);
static_assert(is_same<common_type<const bool&,bool&&>::type,bool>::value);
static_assert(is_same<common_type<const char&,volatile char&&>::type,char>::value);
static_assert(is_same<common_type<const unsigned short&,unsigned short&&>::type,unsigned short>::value);
static_assert(is_same<common_type<volatile unsigned long&,const long long&>::type,unsigned long long>::value);
static_assert(is_same<common_type<char32_t,int>::type,common_type<int,char32_t>::type>::value);
static_assert(is_same<common_type<wchar_t,unsigned>::type,common_type<unsigned,wchar_t>::type>::value);

// Actual vendor's four signedness branches for integral range checks.
namespace vendor_shape {
template<class Of,class T,bool OfSigned=std::is_signed<Of>::value,bool TSigned=std::is_signed<T>::value>
struct check;
template<class Of,class T> struct check<Of,T,false,false> {
    static constexpr bool test(T val) {
        using C=typename std::common_type<Of,T>::type;
        return static_cast<C>(val)<=static_cast<C>((std::numeric_limits<Of>::max)());
    }
};
template<class Of,class T> struct check<Of,T,true,false> {
    static constexpr bool test(T val) {
        using C=typename std::common_type<Of,T>::type;
        return static_cast<C>(val)<=static_cast<C>((std::numeric_limits<Of>::max)());
    }
};
template<class Of,class T> struct check<Of,T,false,true> {
    static constexpr bool test(T val) {
        using C=typename std::common_type<Of,T>::type;
        return val>=0&&static_cast<C>(val)<=static_cast<C>((std::numeric_limits<Of>::max)());
    }
};
template<class Of,class T> struct check<Of,T,true,true> {
    static constexpr bool test(T val) {
        using C=typename std::common_type<Of,T>::type;
        return static_cast<C>(val)>=static_cast<C>((std::numeric_limits<Of>::min)())&&
               static_cast<C>(val)<=static_cast<C>((std::numeric_limits<Of>::max)());
    }
};
}
static_assert(vendor_shape::check<unsigned char,unsigned>::test(255u));
static_assert(!vendor_shape::check<unsigned char,unsigned>::test(256u));
static_assert(vendor_shape::check<short,unsigned>::test(32767u));
static_assert(!vendor_shape::check<short,unsigned>::test(32768u));
static_assert(!vendor_shape::check<unsigned short,int>::test(-1));
static_assert(vendor_shape::check<unsigned short,int>::test(65535));
static_assert(!vendor_shape::check<unsigned short,int>::test(65536));
static_assert(vendor_shape::check<short,int>::test(-32768));
static_assert(vendor_shape::check<short,int>::test(32767));
static_assert(!vendor_shape::check<short,int>::test(-32769));
static_assert(!vendor_shape::check<short,int>::test(32768));
static_assert(vendor_shape::check<long long,unsigned>::test(0xffffffffu));
static_assert(!vendor_shape::check<unsigned long long,long long>::test(-1ll));
static_assert(vendor_shape::check<long long,unsigned long long>::test(0x7fffffffffffffffull));
static_assert(!vendor_shape::check<long long,unsigned long long>::test(0x8000000000000000ull));
int calls=0;
template<class Of,class T> bool probe(T val) {
    ++calls;
    return vendor_shape::check<Of,T>::test(val);
}
int main(int argc,char**){
    if(calls!=0)return 1;
    const int offset=argc-1;
    if(!probe<unsigned char>(static_cast<unsigned>(255+offset))||
       probe<unsigned char>(static_cast<unsigned>(256+offset)))return 2;
    if(!probe<short>(static_cast<unsigned>(32767+offset))||
       probe<short>(static_cast<unsigned>(32768+offset)))return 3;
    if(probe<unsigned short>(-1-offset)||!probe<unsigned short>(65535-offset)||
       probe<unsigned short>(65536+offset))return 4;
    if(!probe<short>(-32768+offset)||!probe<short>(32767-offset)||
       probe<short>(-32769-offset)||probe<short>(32768+offset))return 5;
    if(!probe<long long>(0x7fffffffffffffffull)||
       probe<long long>(0x8000000000000000ull))return 6;
    if(calls!=13)return 7;
    return 42;
}

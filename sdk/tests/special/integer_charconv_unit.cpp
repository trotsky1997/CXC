// SPDX-License-Identifier: Apache-2.0
#include <cx/charconv_integer.hpp>
#include <cerrno>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
template<class T>concept ConvertsInteger=requires(char* p,T n){std::to_chars(p,p,n);};
static_assert(!ConvertsInteger<bool>);
template<class T>bool round_trip(T n,int base){
    char output[130]{};
    auto written=std::to_chars(output,output+sizeof(output),n,base);
    if(written.ec!=std::errc{})return false;
    T parsed{};
    auto read=std::from_chars(output,written.ptr,parsed,base);
    return read.ec==std::errc{} && read.ptr==written.ptr && parsed==n;
}
template<class T>void boundaries(){
    for(int base=2;base<=36;++base){
        expect(round_trip<T>(std::numeric_limits<T>::min(),base));
        expect(round_trip<T>(std::numeric_limits<T>::max(),base));
        expect(round_trip<T>(T(0),base));
        if constexpr(std::is_signed_v<T>)expect(round_trip<T>(T(-1),base));
    }
}
constexpr bool constexpr_conversion(){
    char output[8]{};
    auto result=std::to_chars(output,output+8,-255,16);
    if(result.ec!=std::errc{} || result.ptr!=output+3 || output[0]!='-' || output[1]!='f' || output[2]!='f')return false;
    int n=0;
    auto parsed=std::from_chars(output,result.ptr,n,16);
    return parsed.ec==std::errc{} && parsed.ptr==result.ptr && n==-255;
}
static_assert(constexpr_conversion());
int main(){
    boundaries<char>();boundaries<signed char>();boundaries<unsigned char>();
    boundaries<short>();boundaries<unsigned short>();boundaries<int>();boundaries<unsigned>();
    boundaries<long>();boundaries<unsigned long>();boundaries<long long>();boundaries<unsigned long long>();
    char exact[20];
    auto written=std::to_chars(exact,exact+20,(-9223372036854775807LL-1));
    const char minimum[]="-9223372036854775808";
    expect(written.ec==std::errc{} && written.ptr==exact+20);
    for(unsigned i=0;i<20;++i)expect(exact[i]==minimum[i]);
    char short_output[2]={'#','#'};
    written=std::to_chars(short_output,short_output+2,123);
    expect(written.ec==std::errc::value_too_large && written.ptr==short_output+2);
    expect(short_output[0]=='#' && short_output[1]=='#');
    written=std::to_chars(nullptr,nullptr,0);
    expect(written.ec==std::errc::value_too_large && written.ptr==nullptr);
    int signed_value=17;
    const char plus[]="+12";
    auto read=std::from_chars(plus,plus+3,signed_value);
    expect(read.ec==std::errc::invalid_argument && read.ptr==plus && signed_value==17);
    const char whitespace[]=" 12";
    read=std::from_chars(whitespace,whitespace+3,signed_value);
    expect(read.ec==std::errc::invalid_argument && read.ptr==whitespace && signed_value==17);
    read=std::from_chars(nullptr,nullptr,signed_value);
    expect(read.ec==std::errc::invalid_argument && read.ptr==nullptr && signed_value==17);
    unsigned unsigned_value=19;
    const char negative[]="-1";
    auto unsigned_read=std::from_chars(negative,negative+2,unsigned_value);
    expect(unsigned_read.ec==std::errc::invalid_argument && unsigned_read.ptr==negative && unsigned_value==19);
    const char prefix[]="0x12";
    read=std::from_chars(prefix,prefix+4,signed_value,16);
    expect(read.ec==std::errc{} && read.ptr==prefix+1 && signed_value==0);
    unsigned char byte=7;
    const char overflow[]="256suffix";
    auto byte_read=std::from_chars(overflow,overflow+9,byte);
    expect(byte_read.ec==std::errc::result_out_of_range && byte_read.ptr==overflow+3 && byte==7);
    signed char small=3;
    const char underflow[]="-129!";
    auto small_read=std::from_chars(underflow,underflow+5,small);
    expect(small_read.ec==std::errc::result_out_of_range && small_read.ptr==underflow+4 && small==3);
    const char base36[]="Z!";
    read=std::from_chars(base36,base36+2,signed_value,36);
    expect(read.ec==std::errc{} && read.ptr==base36+1 && signed_value==35);
    errno=17;
    char preserved[4]{};
    auto no_errno=std::to_chars(preserved,preserved+4,123);
    int parsed_preserved=0;
    auto parsed_no_errno=std::from_chars(preserved,no_errno.ptr,parsed_preserved);
    expect(parsed_no_errno.ec==std::errc{} && parsed_preserved==123 && errno==17);
    return finish();
}

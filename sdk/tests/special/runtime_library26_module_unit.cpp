// SPDX-License-Identifier: Apache-2.0
import std;
#include "runtime_ieee_test.hpp"
using fraction=std::ratio_multiply<std::ratio<2,3>,std::ratio<9,4>>;
static_assert(std::ratio_equal<fraction,std::ratio<3,2>>::value);
static_assert(std::ratio_less_v<std::milli,std::centi>);
int main(){
    const unsigned line=__LINE__+1;
    const auto location=std::source_location::current();
    runtime_unit::expect(location.line()==line&&location.file_name()[0]!=0);
    runtime_unit::expect(std::iswalpha(L'A')&&std::iswctype(L'7',std::wctype("digit")));
    runtime_unit::expect(std::towctrans(L'Q',std::wctrans("tolower"))==L'q');
    runtime_unit::expect(::strcasecmp("MoDuLe","module")==0&&::ffs(8)==4);
    char bytes[]{1,2,3,4};::bcopy(bytes,bytes+1,3);runtime_unit::expect(bytes[1]==1&&bytes[3]==3);::bzero(bytes,4);
    runtime_unit::expect(bytes[0]==0&&bytes[3]==0);
    int value=0;runtime_unit::expect(!cx::checked_mul(&value,6,7)&&value==42);
    runtime_unit::expect(cx::rt::stdc_count_ones(15u)==4&&cx::rt::stdc_first_trailing_one(8u)==4);
    int input[]{1,2,3},scanned[3]{};
    std::transform_exclusive_scan(input,input+3,scanned,0,std::plus<>{},[](int n){return n*n;});
    runtime_unit::expect(scanned[0]==0&&scanned[1]==1&&scanned[2]==5);
    runtime_unit::expect(std::midpoint(7u,2u)==5u&&std::gcd(-42,56u)==14u);
    char text[32];auto encoded=std::to_chars(text,text+32,3.0,std::chars_format::hex);double parsed=0;
    auto decoded=std::from_chars(text,encoded.ptr,parsed,std::chars_format::hex);
    runtime_unit::expect(encoded.ec==std::errc{}&&decoded.ec==std::errc{}&&decoded.ptr==encoded.ptr&&parsed==3.0);
    return runtime_unit::finish();
}

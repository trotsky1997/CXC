// SPDX-License-Identifier: Apache-2.0
// Exercise the production PA2 literal classifier and actual rounding codecs.
#include "lex/number_literal.h"
#include "lex/interchange_float.h"
#include <array>
#include <cassert>
#include <charconv>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <string_view>
using K=NumberLiteralKind;
using T=FundamentalType;
using D=NumberDialect;
NumberLiteral classify(std::string_view s,D d=D::Cxx29){
    return ClassifyNumber(s.data(),s.size(),d,target_model::Target::Linux);
}
static unsigned integers=0,floats=0,rejected=0,ud=0;
void exact(std::string_view s,T t,std::uint64_t value,D d=D::Cxx29) {
    auto actual=classify(s,d);
    assert(actual.kind==K::Integer && actual.type==t && actual.integer==value);++integers;
}
void invalid(std::string_view s,D d=D::Cxx29){
    auto actual=classify(s,d);assert(actual.kind==K::Invalid);++rejected;
}
void rounding(std::string_view s,T type,std::uint64_t low,std::uint64_t high,bool finite=true) {
    auto actual=classify(s,D::HostedCxx29);assert(actual.kind==K::Floating && actual.type==type);
    std::array<unsigned char,16> bytes{};std::string scratch;
    assert(ScanFloatingValue(s.data(),actual.suffix_begin,type,scratch,bytes.data(),target_model::Target::Linux)==finite);
    std::uint64_t l{},h{};std::memcpy(&l,bytes.data(),8);std::memcpy(&h,bytes.data()+8,8);
    assert(l==low&&h==high);++floats;
}
int main(){
    struct Row{std::uint64_t n;T decimal,nondecimal,usuffix;bool dec_valid;};
    constexpr auto max=std::numeric_limits<std::uint64_t>::max();
    const Row rows[]={
        {0,T::Int,T::Int,T::UnsignedInt,true},{1,T::Int,T::Int,T::UnsignedInt,true},
        {0x7fffffff,T::Int,T::Int,T::UnsignedInt,true},
        {0x80000000,T::LongInt,T::UnsignedInt,T::UnsignedInt,true},
        {0xffffffff,T::LongInt,T::UnsignedInt,T::UnsignedInt,true},
        {0x100000000,T::LongInt,T::LongInt,T::UnsignedLongInt,true},
        {0x7fffffffffffffffULL,T::LongInt,T::LongInt,T::UnsignedLongInt,true},
        {0x8000000000000000ULL,T::Int,T::UnsignedLongInt,T::UnsignedLongInt,false},
        {max,T::Int,T::UnsignedLongInt,T::UnsignedLongInt,false}
    };
    for(auto row:rows)for(auto base:{2,8,10,16}){
        std::array<char,70> buffer{};
        auto result=std::to_chars(buffer.data(),buffer.data()+buffer.size(),row.n,base);assert(result.ec==std::errc{});
        std::string digits(buffer.data(),result.ptr),prefix=base==2?"0b":base==16?"0x":base==8?"0o":"";
        std::string spelling=prefix+digits;
        if(base!=10||row.dec_valid)exact(spelling,base==10?row.decimal:row.nondecimal,row.n);
        else invalid(spelling);
        exact(spelling+"u",row.usuffix,row.n);
        exact(spelling+"ULL",T::UnsignedLongLongInt,row.n);
        if(row.n<=0x7fffffffffffffffULL)exact(spelling+"ll",T::LongLongInt,row.n);
        else if(base!=10)exact(spelling+"ll",T::UnsignedLongLongInt,row.n);
        else invalid(spelling+"ll");
        if(digits.size()>2){
            digits.insert(digits.size()-1,"'");
            exact(prefix+digits+"u",row.usuffix,row.n);
        }
    }
    // Grammar gates belonging to the course dialect and subsequent editions.
    exact("077",T::Int,63,D::Cxx11);
    invalid("0b11",D::Cxx11);exact("0b11",T::Int,3,D::Cxx14);
    invalid("1'000",D::Cxx11);exact("1'000",T::Int,1000,D::Cxx14);
    invalid("0o77",D::Cxx23);exact("0o77",T::Int,63,D::Cxx29);
    invalid("0x1p2",D::Cxx14);
    for(auto s:{"0b2","0b102","0o8","0o128","08","0x","0x'1","0b'1",
                "1''2","1'","1e+","0x1p","1.0e'2","1.2.3","1lL","1uU",
                "18446744073709551616ull","0x10000000000000000ull"}) {
        invalid(s);
    }
    invalid("0b1"+std::string(64,'0')+"ull");
    for(auto s:{"18446744073709551615_tag","18446744073709551616_tag","0b111_tag","0o777_tag"}){
        auto a=classify(s);assert(a.kind==K::UserDefinedInteger);
        std::string input(s);assert(input.substr(a.suffix_begin)=="_tag");
        std::uint64_t parsed=0;bool ok=UserIntegerValue(s,a.suffix_begin,parsed);
        if(input=="18446744073709551616_tag")assert(!ok);
        else {assert(ok);assert(parsed==(input.starts_with("0b")?7:input.starts_with("0o")?511:max));}
        ++ud;
    }
    // IEEE binary16 ties, subnormals, finite max, overflow; non-hex decimal ties.
    rounding("0x1.002p0f16",T::Float16,0x3c00,0);
    rounding("0x1.006p0f16",T::Float16,0x3c02,0);
    rounding("1.00048828125f16",T::Float16,0x3c00,0);
    rounding("0x1p-24f16",T::Float16,1,0);
    rounding("0x1p-25f16",T::Float16,0,0);
    rounding("0x1.ffcp15f16",T::Float16,0x7bff,0);
    rounding("0x1.ffep15f16",T::Float16,0x7c00,0,false);
    rounding("0x1.0p0f",T::Float,0x3f800000,0);
    rounding("0x1.000001p0f",T::Float,0x3f800000,0);
    rounding("0x1.000003p0f",T::Float,0x3f800002,0);
    rounding("0x1p-149f",T::Float,1,0);
    rounding("0x1p-150f",T::Float,0,0);
    rounding("0x1p128f",T::Float,0x7f800000,0,false);
    rounding("0x1p-1074",T::Double,1,0);
    rounding("0x1p-1075",T::Double,0,0);
    rounding("0x1p1024",T::Double,0x7ff0000000000000ULL,0,false);
    rounding("0x1p-16494f128",T::Float128,1,0);
    rounding("0x1p-16495f128",T::Float128,0,0);
    rounding("0x1p0f128",T::Float128,0,0x3fff000000000000ULL);
    rounding("0x1p16384f128",T::Float128,0,0x7fff000000000000ULL,false);
    std::printf("PA2 production literal model: integer=%u invalid=%u ud=%u rounded=%u\n",integers,rejected,ud,floats);
}

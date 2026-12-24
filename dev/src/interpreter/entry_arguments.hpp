// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "scalar.hpp"
#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <initializer_list>
#include <limits>
#include <string_view>

namespace cxc::interpret::cli {
// Scalar values are interpreted data, never host addresses or program argv.
// The exact native LowIR signature remains authoritative in Engine::run.
inline Result<Scalar> entry_argument(std::string_view argument) {
    const auto colon=argument.find(':');
    if(colon==std::string_view::npos || colon==0 || colon+1==argument.size() || argument.find('\0')!=std::string_view::npos)
        return Result<Scalar>::failure(ErrorCode::malformed,"entry argument requires KIND:VALUE");
    const auto name=argument.substr(0,colon), literal=argument.substr(colon+1);
    using K=lowir::TypeKind;
    K kind=K::Void;
    for(const auto& item:{std::pair{"i1",K::I1},std::pair{"i8",K::I8},std::pair{"u8",K::U8},
        std::pair{"i16",K::I16},std::pair{"u16",K::U16},std::pair{"i32",K::I32},std::pair{"u32",K::U32},
        std::pair{"i64",K::I64},std::pair{"f32",K::F32},std::pair{"f64",K::F64}})
        if(name==item.first) kind=item.second;
    if(kind==K::Void) return Result<Scalar>::failure(ErrorCode::unsupported,"entry arguments support explicit scalar kinds; strings, pointers and C argc/argv are unavailable");
    if(kind==K::I1) {
        if(literal=="true" || literal=="1") return make_integer(kind,1);
        if(literal=="false" || literal=="0") return make_integer(kind,0);
        return Result<Scalar>::failure(ErrorCode::type,"i1 entry argument requires true, false, 0 or 1");
    }
    if(floating_kind(kind)) {
        const std::string text(literal);
        char* end=nullptr; errno=0;
        const auto value=std::strtod(text.c_str(),&end);
        if(end==text.c_str() || end!=text.c_str()+text.size())
            return Result<Scalar>::failure(ErrorCode::malformed,"floating entry argument must be one complete numeric literal");
        if(errno==ERANGE || !std::isfinite(value) || (kind==K::F32 && std::abs(value)>std::numeric_limits<float>::max()))
            return Result<Scalar>::failure(ErrorCode::overflow,"entry argument is outside the supported finite floating range");
        return make_float(kind,value);
    }
    if(lowir::is_unsigned(kind)) {
        std::uint64_t value=0;
        const auto parsed=std::from_chars(literal.data(),literal.data()+literal.size(),value);
        if(parsed.ec==std::errc::result_out_of_range || (parsed.ec==std::errc{} && value>integer_mask(kind)))
            return Result<Scalar>::failure(ErrorCode::overflow,"unsigned entry argument is outside its explicit scalar range");
        if(parsed.ec!=std::errc{} || parsed.ptr!=literal.data()+literal.size())
            return Result<Scalar>::failure(ErrorCode::malformed,"unsigned entry argument requires a decimal integer");
        return make_integer(kind,value);
    }
    std::int64_t value=0;
    const auto parsed=std::from_chars(literal.data(),literal.data()+literal.size(),value);
    if(parsed.ec==std::errc::result_out_of_range)
        return Result<Scalar>::failure(ErrorCode::overflow,"signed entry argument is outside its explicit scalar range");
    if(parsed.ec!=std::errc{} || parsed.ptr!=literal.data()+literal.size())
        return Result<Scalar>::failure(ErrorCode::malformed,"signed entry argument requires a decimal integer");
    const auto width=lowir::integer_bits(kind);
    if(width<64 && (value<-(std::int64_t(1)<<(width-1)) || value>(std::int64_t(1)<<(width-1))-1))
        return Result<Scalar>::failure(ErrorCode::overflow,"signed entry argument is outside its explicit scalar range");
    return make_integer(kind,static_cast<std::uint64_t>(value));
}
} // namespace cxc::interpret::cli

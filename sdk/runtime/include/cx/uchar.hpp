// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "mbstate.hpp"
#include "utf16_multibyte.hpp"
#include "utf32.hpp"
#include "utf8_scalar_conversion.hpp"
#include "utf16_scalar_conversion.hpp"
extern "C" {
__SIZE_TYPE__ mbrtoc16(char16_t*,const char*,__SIZE_TYPE__,mbstate_t*) noexcept;
__SIZE_TYPE__ c16rtomb(char*,char16_t,mbstate_t*) noexcept;
__SIZE_TYPE__ mbrtoc32(char32_t*,const char*,__SIZE_TYPE__,mbstate_t*) noexcept;
__SIZE_TYPE__ c32rtomb(char*,char32_t,mbstate_t*) noexcept;
}
namespace std {using ::mbrtoc16,::c16rtomb,::mbrtoc32,::c32rtomb;}

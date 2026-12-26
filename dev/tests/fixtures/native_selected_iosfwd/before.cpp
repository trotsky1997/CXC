// SPDX-License-Identifier: Apache-2.0
#if defined(CX_IOSFWD_SOURCE_PROBE)
#include "../../../../sdk/runtime/include/cx/iosfwd_declarations.hpp"
#else
#include <iosfwd>
#endif
#include <string>
#include <type_traits>

static_assert(std::is_same<std::ostream,std::basic_ostream<char,std::char_traits<char>>>::value);
static_assert(std::is_same<std::istream,std::basic_istream<char,std::char_traits<char>>>::value);
static_assert(std::is_same<std::streambuf,std::basic_streambuf<char,std::char_traits<char>>>::value);
static_assert(std::is_same<std::string,std::basic_string<char,std::char_traits<char>,std::allocator<char>>>::value);
std::ostream* opaque_output(std::ostream* value) noexcept {return value;}
const std::istream* opaque_input(const std::istream* value) noexcept {return value;}
std::ios& opaque_ios(std::ios& value) noexcept {return value;}
std::filebuf& opaque_file(std::filebuf& value) noexcept {return value;}
int observe_before() {
    std::string actual("before");
    return actual.size()==6 && actual[0]=='b' && actual[5]=='e' ? 17 : 0;
}

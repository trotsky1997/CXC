// SPDX-License-Identifier: Apache-2.0
#include <string>
#if defined(CX_IOSFWD_SOURCE_PROBE)
#include "../../../../sdk/runtime/include/cx/iosfwd_declarations.hpp"
#else
#include <iosfwd>
#endif
#include <type_traits>

static_assert(std::is_same<std::iostream,std::basic_iostream<char,std::char_traits<char>>>::value);
static_assert(std::is_same<std::wostream,std::basic_ostream<wchar_t,std::char_traits<wchar_t>>>::value);
static_assert(std::is_same<std::stringstream,std::basic_stringstream<char,std::char_traits<char>,std::allocator<char>>>::value);
static_assert(std::is_same<std::string,std::basic_string<char,std::char_traits<char>,std::allocator<char>>>::value);
std::ostream* opaque_output(std::ostream*) noexcept;
const std::istream* opaque_input(const std::istream*) noexcept;
std::ios& opaque_ios(std::ios&) noexcept;
std::filebuf& opaque_file(std::filebuf&) noexcept;
int observe_before();

int main() {
    // No stream object is fabricated or dereferenced. Actual owning string
    // allocations/access remain supplied by the already selected component.
    std::string actual("after");
    if(actual.size()!=5 || actual[0]!='a' || actual[4]!='r') return 1;
    if(opaque_output(nullptr)!=nullptr || opaque_input(nullptr)!=nullptr) return 2;
    return observe_before()==17 ? 42 : 3;
}

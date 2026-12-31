// SPDX-License-Identifier: Apache-2.0
#include <cx/iosfwd_declarations.hpp>
#include <stdexcept>
#include <type_traits>
static_assert(std::is_same<std::ostream,std::basic_ostream<char,std::char_traits<char>>>::value);
static_assert(std::is_same<std::wistream,std::basic_istream<wchar_t,std::char_traits<wchar_t>>>::value);
static_assert(std::is_same<std::string,std::basic_string<char,std::char_traits<char>,std::allocator<char>>>::value);
std::ostream* opaque_output(std::ostream* value) noexcept {return value;}
void throw_with_string() {
    if(opaque_output(nullptr)!=nullptr)throw std::logic_error("unexpected stream pointer");
    std::string message("string-fwd-split");
    throw std::runtime_error(message);
}

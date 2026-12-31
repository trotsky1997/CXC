// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <stdexcept>
#include <string>

namespace driver {
// Actual source-view command line synthesizes its macro prefix ahead of
// the user's definitions and forced includes. This is not a string
// insertion interface: the five exact old prepends determine ordering.
struct SourceMacroText {const char* data;std::size_t size;};
template<std::size_t N>
constexpr SourceMacroText source_macro_literal(const char (&text)[N]) noexcept {
    return {text,N-1};
}
inline void prepend_source_macros(std::string& tail,int optimization,bool optional_inlining,
    bool optimize_size,unsigned pic,unsigned pie) {
    if(pic>2||pie>2)throw std::invalid_argument("invalid source macro PIC/PIE level");
    constexpr SourceMacroText empty{nullptr,0};
    const SourceMacroText parts[]={
        pie==1?source_macro_literal("#define __PIE__ 1\n#define __pie__ 1\n"):
        pie==2?source_macro_literal("#define __PIE__ 2\n#define __pie__ 2\n"):empty,
        pic==1?source_macro_literal("#define __PIC__ 1\n#define __pic__ 1\n"):
        pic==2?source_macro_literal("#define __PIC__ 2\n#define __pic__ 2\n"):empty,
        optimize_size?source_macro_literal("#define __OPTIMIZE_SIZE__ 1\n"):empty,
        optimization==0||!optional_inlining?source_macro_literal("#define __NO_INLINE__ 1\n"):empty,
        optimization>0?source_macro_literal("#define __OPTIMIZE__ 1\n"):empty
    };
    std::size_t size=tail.size();
    for(const auto& part:parts) {
        if(part.size>static_cast<std::size_t>(-1)-size)throw std::length_error("source macro prefix is too large");
        size+=part.size;
    }
    if(size==tail.size())return;
    std::string prefix;
    prefix.reserve(size);
    for(const auto& part:parts)if(part.size)prefix.append(part.data,part.size);
    prefix.append(tail.data(),tail.size());
    tail.swap(prefix);
}
} // namespace driver

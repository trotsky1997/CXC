// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <cstring>

namespace cx::rt {

// Ordinary Native byte-character primitives for the owning string/view
// prerequisites. Valid source/destination extents are the caller's
// responsibility. This is not full std::char_traits (streams/state/
// comparison categories/constexpr bulk operations are not supplied).
struct char_traits_core {
    using char_type = char;
    using int_type = int;

    static constexpr void assign(char_type& destination,const char_type& source) noexcept {
        destination = source;
    }
    static constexpr bool eq(char_type a,char_type b) noexcept { return a == b; }
    static constexpr bool lt(char_type a,char_type b) noexcept {
        return static_cast<unsigned char>(a) < static_cast<unsigned char>(b);
    }

    // Actual pinned Native memory/string provider operations. A zero
    // extent needs no valid memory pointer and does not call that provider.
    static int compare(const char_type* a,const char_type* b,std::size_t count) noexcept {
        return count ? std::memcmp(a,b,count) : 0;
    }
    static std::size_t length(const char_type* nul_terminated) noexcept {
        return std::strlen(nul_terminated);
    }
    static constexpr const char_type* find(const char_type* data,std::size_t count,
                                           const char_type& value) noexcept {
        for (std::size_t i=0;i<count;++i)
            if (eq(data[i],value)) return data+i;
        return nullptr;
    }

    // copy requires non-overlapping ranges; move allows overlap in either
    // direction. Both return the actual destination. No ordering of
    // unrelated source/destination pointers is performed here.
    static char_type* copy(char_type* destination,const char_type* source,std::size_t count) noexcept {
        return count ? static_cast<char_type*>(std::memcpy(destination,source,count)) : destination;
    }
    static char_type* move(char_type* destination,const char_type* source,std::size_t count) noexcept {
        return count ? static_cast<char_type*>(std::memmove(destination,source,count)) : destination;
    }
    static char_type* assign(char_type* destination,std::size_t count,char_type value) noexcept {
        return count ? static_cast<char_type*>(std::memset(destination,static_cast<unsigned char>(value),count))
                     : destination;
    }

    static constexpr int_type to_int_type(char_type c) noexcept {
        return static_cast<unsigned char>(c);
    }
    static constexpr char_type to_char_type(int_type c) noexcept { return static_cast<char_type>(c); }
    static constexpr bool eq_int_type(int_type a,int_type b) noexcept { return a == b; }
    static constexpr int_type eof() noexcept { return -1; }
    static constexpr int_type not_eof(int_type c) noexcept { return c == eof() ? 0 : c; }
};

} // namespace cx::rt

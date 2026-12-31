// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/char_traits_core.hpp>

struct cx_mbstate;
namespace std {
template<class State> class fpos;
template<class Char> struct char_traits;
template<> struct char_traits<char> : cx::rt::char_traits_core {
    using state_type = ::cx_mbstate;
    using off_type = long;
    using pos_type = fpos<state_type>;
};
} // namespace std

namespace cx::rt::code_unit_detail {
template<class T> struct traits {
    using char_type = T;
    static constexpr bool eq(T a, T b) noexcept { return a == b; }
    static constexpr bool lt(T a, T b) noexcept { return a < b; }
    static constexpr std::size_t length(const T* p) noexcept {
        std::size_t n = 0;
        while (p[n] != T{}) ++n;
        return n;
    }
    static constexpr const T* find(const T* data, std::size_t n, T value) noexcept {
        for (std::size_t i = 0; i < n; ++i)
            if (eq(data[i], value)) return data + i;
        return nullptr;
    }
    static constexpr int compare(const T* a, const T* b, std::size_t n) noexcept {
        for (std::size_t i = 0; i < n; ++i) {
            if (a[i] < b[i]) return -1;
            if (b[i] < a[i]) return 1;
        }
        return 0;
    }
};
}

namespace std {
template<> struct char_traits<wchar_t> : cx::rt::code_unit_detail::traits<wchar_t> {};
template<> struct char_traits<char16_t> : cx::rt::code_unit_detail::traits<char16_t> {};
template<> struct char_traits<char32_t> : cx::rt::code_unit_detail::traits<char32_t> {};
#if __cplusplus >= 202002L
template<> struct char_traits<char8_t> : cx::rt::code_unit_detail::traits<char8_t> {};
#endif
} // namespace std

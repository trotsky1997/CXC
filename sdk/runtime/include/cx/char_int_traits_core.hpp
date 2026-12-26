// SPDX-License-Identifier: Apache-2.0
#pragma once
namespace cx::rt {
// Exact integer-only part of the existing character traits. No character
// conversion, pointer extent, storage, or implicit object is needed.
struct char_int_traits_core {
    static constexpr bool eq_int_type(int a,int b) noexcept { return a == b; }
    static constexpr int eof() noexcept { return -1; }
    static constexpr int not_eof(int c) noexcept { return c == eof() ? 0 : c; }
};
}

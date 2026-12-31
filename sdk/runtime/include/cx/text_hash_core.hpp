// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>

namespace cx::rt {

// Shared existing deterministic code-unit fold. Explicit length, valid
// caller-provided range, no NUL termination assumption, host bits headers,
// allocation, or cryptographic claim. Unsigned is the actual unsigned
// code-unit type corresponding to CodeUnit.
template<class CodeUnit,class Unsigned>
constexpr std::size_t text_key_fold(const CodeUnit* text,std::size_t count) noexcept {
    std::size_t result = 0;
    for (std::size_t i = 0; i < count; ++i)
        result = result * 131 + static_cast<Unsigned>(text[i]);
    return result;
}

constexpr std::size_t char_text_hash(const char* text,std::size_t count) noexcept {
    return cx::rt::text_key_fold<char,unsigned char>(text,count);
}

} // namespace cx::rt

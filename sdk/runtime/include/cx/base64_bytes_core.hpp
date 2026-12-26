// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>

namespace cx::rt {

// Exact encoded size, without overflow in count+2 or groups*4.
constexpr bool base64_encoded_size(std::size_t count,std::size_t& output) noexcept {
    const std::size_t groups = count / 3 + (count % 3 != 0);
    if (groups > static_cast<std::size_t>(-1) / 4) return false;
    output = groups * 4;
    return true;
}

// Shared actual CXC diagnostic byte encoding. Caller supplies a valid
// stable input extent and a sink bool(const char*,size_t) that consumes
// each local quartet before returning. No source NUL/UTF-8 assumption.
template<class Sink>
bool emit_base64_bytes(const char* input,std::size_t count,Sink& sink) {
    if (count && !input) return false;
    static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::size_t i = 0;
    while (i < count) {
        const std::size_t left = count - i;
        unsigned bits = static_cast<unsigned char>(input[i]) << 16;
        if (left > 1) bits |= static_cast<unsigned char>(input[i+1]) << 8;
        if (left > 2) bits |= static_cast<unsigned char>(input[i+2]);
        const char quartet[4] = {
            alphabet[bits >> 18], alphabet[(bits >> 12) & 63],
            left > 1 ? alphabet[(bits >> 6) & 63] : '=',
            left > 2 ? alphabet[bits & 63] : '='
        };
        if (!sink(quartet,4)) return false;
        if (left <= 3) break;
        i += 3;
    }
    return true;
}

} // namespace cx::rt

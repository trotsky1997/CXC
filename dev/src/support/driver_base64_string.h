// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <string>
#include <cx/base64_bytes_core.hpp>

namespace cxc::support {
inline std::string base64(const std::string& value)
{
    std::string result;
    std::size_t encoded = 0;
    if (cx::rt::base64_encoded_size(value.size(),encoded) && encoded <= result.max_size())
        result.reserve(encoded);
    auto sink = [&](const char* bytes,std::size_t count) {
        result.append(bytes,count);
        return true;
    };
    // std::string owns the current production result; the identical
    // byte encoder also has a finite Native allocation-backed sink.
    (void)cx::rt::emit_base64_bytes(value.data(),value.size(),sink);
    return result;
}
} // namespace cxc::support

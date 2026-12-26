// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <ostream>
#include <string>
#include "quoted_byte_runs.h"
namespace support {
inline void write_json_string(std::ostream& out, const std::string& value)
{
    auto emit = [&](const char* bytes,std::size_t count) {
        out.write(bytes,static_cast<std::streamsize>(count));
        return static_cast<bool>(out);
    };
    auto width = [](std::size_t) -> std::size_t { return 1; };
    (void)::cxc::support::emit_quoted_bytes(emit,value.data(),value.size(),
        ::cxc::support::QuoteControls::unicode_all,width);
}

}

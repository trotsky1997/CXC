// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <ostream>
#include <string>
namespace support {
inline void write_json_string(std::ostream& out, const std::string& value)
{
    static const char hex[] = "0123456789abcdef";
    out.put('"');
    for (unsigned char c : value) {
        switch (c) {
        case '"': out << "\\\""; break;
        case '\\': out << "\\\\"; break;
        default:
            if (c < 0x20) {
                out << "\\u00";
                out.put(hex[c >> 4]);
                out.put(hex[c & 15]);
            } else {
                out.put(static_cast<char>(c));
            }
        }
    }
    out.put('"');
}

}

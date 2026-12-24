// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "scalar.hpp"
#include <cmath>
#include <iomanip>
#include <limits>
#include <ostream>
#include <sstream>
#include <string_view>

namespace cxc::interpret::cli {
inline const char* error_name(ErrorCode code) {
    switch (code) {
    case ErrorCode::none: return "none";
    case ErrorCode::unsupported: return "unsupported";
    case ErrorCode::malformed: return "malformed";
    case ErrorCode::type: return "type";
    case ErrorCode::division_by_zero: return "division_by_zero";
    case ErrorCode::overflow: return "overflow";
    case ErrorCode::bounds: return "bounds";
    case ErrorCode::uninitialized: return "uninitialized";
    case ErrorCode::invalid_address: return "invalid_address";
    case ErrorCode::limit: return "limit";
    case ErrorCode::cancelled: return "cancelled";
    case ErrorCode::missing_symbol: return "missing_symbol";
    case ErrorCode::external_call: return "external_call";
    case ErrorCode::trap: return "trap";
    case ErrorCode::syntax: return "syntax";
    case ErrorCode::thrown: return "thrown"; // Engine-internal propagation only.
    case ErrorCode::uncaught_exception: return "uncaught_exception";
    case ErrorCode::terminated: return "terminated";
    }
    return "unknown";
}
inline void string(std::ostream& output, std::string_view value) {
    constexpr char digits[] = "0123456789abcdef";
    output << '"';
    for (std::size_t i = 0; i < value.size(); ++i) {
        const auto byte = static_cast<unsigned char>(value[i]);
        if (byte == '"') output << "\\\"";
        else if (byte == '\\') output << "\\\\";
        else if (byte == '\n') output << "\\n";
        else if (byte == '\r') output << "\\r";
        else if (byte == '\t') output << "\\t";
        else if (byte < 0x20) output << "\\u00" << digits[byte >> 4] << digits[byte & 15];
        else if (byte < 0x80) output << static_cast<char>(byte);
        else {
            const std::size_t width = byte >= 0xc2 && byte <= 0xdf ? 2 : byte >= 0xe0 && byte <= 0xef ? 3 : byte >= 0xf0 && byte <= 0xf4 ? 4 : 0;
            bool valid = width && width <= value.size() - i;
            for (std::size_t j = 1; valid && j < width; ++j) {
                const auto next = static_cast<unsigned char>(value[i + j]);
                valid = next >= 0x80 && next <= 0xbf;
                if (j == 1) valid = valid && !(byte == 0xe0 && next < 0xa0) && !(byte == 0xed && next > 0x9f) &&
                    !(byte == 0xf0 && next < 0x90) && !(byte == 0xf4 && next > 0x8f);
            }
            if (valid) { output.write(value.data() + i, static_cast<std::streamsize>(width)); i += width - 1; }
            else output << "\\ufffd";
        }
    }
    output << '"';
}
inline void bytes_hex(std::ostream& output, std::string_view bytes) {
    constexpr char digits[] = "0123456789abcdef";
    output << '"';
    for (const unsigned char byte : bytes) output << digits[byte >> 4] << digits[byte & 15];
    output << '"';
}
inline std::string render(Scalar value) {
    if (value.kind == lowir::TypeKind::Void) return "void";
    if (value.kind == lowir::TypeKind::I1) return truth(value) ? "true" : "false";
    std::ostringstream output;
    if (floating_kind(value.kind)) output << std::setprecision(std::numeric_limits<double>::max_digits10) << float_value(value);
    else if (integer_kind(value.kind)) {
        if (value.kind == lowir::TypeKind::U8 || value.kind == lowir::TypeKind::U16 || value.kind == lowir::TypeKind::U32)
            output << value.bits;
        else output << signed_value(value);
    } else output << "unsupported";
    return output.str();
}
inline const char* type_name(Scalar value) { return lowir_model::spelling(value.kind); }
inline void scalar_value(std::ostream& output, Scalar value) {
    const auto rendered = render(value);
    if (value.kind == lowir::TypeKind::Void) output << "null";
    else if (floating_kind(value.kind) && !std::isfinite(float_value(value))) string(output, rendered);
    else if (integer_kind(value.kind) || floating_kind(value.kind)) output << rendered;
    else string(output, rendered);
}
inline void scalar(std::ostream& output, Scalar value) {
    output << "{\"type\":"; string(output, type_name(value));
    output << ",\"value\":"; scalar_value(output, value);
    output << ",\"display\":"; string(output, render(value));
    std::ostringstream bits; bits << "0x" << std::hex << value.bits;
    output << ",\"bits\":"; string(output, bits.str()); output << '}';
}
inline void error(std::ostream& output, const Error& value) {
    output << "{\"code\":"; string(output, error_name(value.code));
    output << ",\"message\":"; string(output, value.message);
    output << ",\"symbol\":";
    if (value.symbol == lowir::kNoId) output << "null"; else output << value.symbol;
    output << ",\"instruction\":";
    if (value.instruction == lowir::kNoId) output << "null"; else output << value.instruction;
    output << ",\"location\":{\"file\":";
    if (value.source_file.empty()) output << "null"; else string(output, value.source_file);
    output << ",\"fileId\":";
    if (value.location.file) output << value.location.file; else output << "null";
    output << ",\"line\":";
    if (value.location.line) output << value.location.line; else output << "null";
    output << ",\"column\":";
    if (value.location.column) output << value.location.column; else output << "null";
    output << "}}";
}
}

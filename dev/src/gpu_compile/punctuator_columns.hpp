#pragma once

#include "stages.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#if defined(__CUDACC__)
#define CXC_PUNCTUATOR_HD __host__ __device__
#else
#define CXC_PUNCTUATOR_HD
#endif

namespace cxc { namespace gpu_compile {

enum class PunctuatorKind : std::uint8_t {
    none,
    punctuator,
    line_comment_start,
    block_comment_start
};

struct PunctuatorCandidate {
    std::uint8_t length;
    PunctuatorKind kind;
};

// Classify the bytes beginning at offset. The caller owns lexical eligibility,
// including whether this position is inside a literal, comment, or other token.
// A comment start describes only its two-byte opener.
CXC_PUNCTUATOR_HD inline PunctuatorCandidate punctuator_candidate(
    const unsigned char* bytes, std::size_t size, std::size_t offset) noexcept {
    const PunctuatorCandidate none{0, PunctuatorKind::none};
    if (offset >= size || bytes == nullptr) return none;

    const std::size_t remaining = size - offset;
    const unsigned char a = bytes[offset];
    const unsigned char b = remaining >= 2 ? bytes[offset + 1] : 0;
    const unsigned char c = remaining >= 3 ? bytes[offset + 2] : 0;
    const unsigned char d = remaining >= 4 ? bytes[offset + 3] : 0;

    switch (a) {
    case '/':
        if (b == '/') return {2, PunctuatorKind::line_comment_start};
        if (b == '*') return {2, PunctuatorKind::block_comment_start};
        if (b == '=') return {2, PunctuatorKind::punctuator};
        break;
    case '<':
        // C++ maximal-munch exception for <:: followed by neither : nor >.
        if (b == ':' && c == ':' && (remaining == 3 || (d != ':' && d != '>')))
            return {1, PunctuatorKind::punctuator};
        if (b == '<' && c == '=') return {3, PunctuatorKind::punctuator};
        if (b == '=' && c == '>') return {3, PunctuatorKind::punctuator};
        if (b == '<' || b == '=' || b == ':' || b == '%')
            return {2, PunctuatorKind::punctuator};
        break;
    case '>':
        if (b == '>' && c == '=') return {3, PunctuatorKind::punctuator};
        if (b == '>' || b == '=') return {2, PunctuatorKind::punctuator};
        break;
    case '%':
        if (b == ':' && c == '%' && d == ':')
            return {4, PunctuatorKind::punctuator};
        if (b == ':' || b == '>' || b == '=')
            return {2, PunctuatorKind::punctuator};
        break;
    case '-':
        if (b == '>' && c == '*') return {3, PunctuatorKind::punctuator};
        if (b == '>' || b == '-' || b == '=')
            return {2, PunctuatorKind::punctuator};
        break;
    case '.':
        if (b == '.' && c == '.') return {3, PunctuatorKind::punctuator};
        if (b == '*') return {2, PunctuatorKind::punctuator};
        break;
    case ':':
        if (b == ':' || b == '>') return {2, PunctuatorKind::punctuator};
        break;
    case '#':
        if (b == '#') return {2, PunctuatorKind::punctuator};
        break;
    case '+':
        if (b == '+' || b == '=') return {2, PunctuatorKind::punctuator};
        break;
    case '&':
        if (b == '&' || b == '=') return {2, PunctuatorKind::punctuator};
        break;
    case '|':
        if (b == '|' || b == '=') return {2, PunctuatorKind::punctuator};
        break;
    case '*': case '^': case '=': case '!':
        if (b == '=') return {2, PunctuatorKind::punctuator};
        break;
    case '{': case '}': case '[': case ']': case '(': case ')':
    case ';': case ',': case '?': case '~':
        break;
    default:
        return none;
    }
    return {1, PunctuatorKind::punctuator};
}

// One result per input byte, including positions inside longer candidates.
inline std::vector<PunctuatorCandidate> punctuator_columns(const std::string& source) {
    std::vector<PunctuatorCandidate> result(source.size());
    const auto* bytes = reinterpret_cast<const unsigned char*>(source.data());
    for (std::size_t i = 0; i < source.size(); ++i)
        result[i] = punctuator_candidate(bytes, source.size(), i);
    return result;
}

// CUDA implementation is provided by punctuator_columns.cu.
Outcome<std::vector<PunctuatorCandidate>> punctuator_columns_gpu(const std::string& source);

} } // namespace cxc::gpu_compile

#undef CXC_PUNCTUATOR_HD

#pragma once

#include "stages.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// Flags describe original physical bytes. Removed bytes carry exactly one
// splice flag. Surviving bytes may carry token boundary flags.
enum LineSpliceFlag : std::uint8_t {
    splice_backslash = 1u << 0,
    splice_cr        = 1u << 1,
    splice_lf        = 1u << 2,
    token_begin      = 1u << 3,
    token_end        = 1u << 4
};

struct LineSpliceColumns {
    // One entry per physical source byte, including embedded NUL bytes.
    // Token flags describe coarse lexical runs after splice removal. ASCII
    // word bytes and non-ASCII bytes form runs; other non-whitespace bytes
    // are individual units. These flags do not perform C++ tokenization.
    std::vector<std::uint8_t> flags;
};

// Recognizes physical backslash-LF and backslash-CRLF only. No source bytes
// are changed. The lexer remains responsible for language options, comments,
// literals, preprocessing tokens and diagnostics.
Outcome<LineSpliceColumns> line_splice_columns_cpu(const std::string& source);
Outcome<LineSpliceColumns> line_splice_columns_gpu(const std::string& source);
Outcome<LineSpliceColumns> line_splice_columns(const std::string& source, Device requested);

namespace line_splice_detail {

#ifdef __CUDACC__
#define CXC_SPLICE_HD __host__ __device__
#else
#define CXC_SPLICE_HD
#endif

CXC_SPLICE_HD inline std::uint8_t physical_flag(const char* s, std::size_t n,
                                                std::size_t i) noexcept {
    if (s[i] == '\\') {
        if (n - i >= 2 && s[i + 1] == '\n') return splice_backslash;
        if (n - i >= 3 && s[i + 1] == '\r' && s[i + 2] == '\n')
            return splice_backslash;
    } else if (s[i] == '\r') {
        if (i > 0 && s[i - 1] == '\\' && n - i >= 2 && s[i + 1] == '\n')
            return splice_cr;
    } else if (s[i] == '\n') {
        if (i > 0 && s[i - 1] == '\\') return splice_lf;
        if (i >= 2 && s[i - 1] == '\r' && s[i - 2] == '\\') return splice_lf;
    }
    return 0;
}

CXC_SPLICE_HD inline bool word_byte(char c) noexcept {
    const auto b = static_cast<unsigned char>(c);
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') ||
           (b >= '0' && b <= '9') || b == '_' || b >= 128;
}

CXC_SPLICE_HD inline bool space_byte(char c) noexcept {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f';
}

CXC_SPLICE_HD inline std::uint8_t classify_byte(const char* s, std::size_t n,
                                                 std::size_t i) noexcept {
    const auto physical = physical_flag(s, n, i);
    if (physical) return physical;
    if (space_byte(s[i])) return 0;
    std::uint8_t flags = token_begin | token_end;
    if (!word_byte(s[i])) return flags;

    // Look through complete adjacent physical splices in either direction.
    // All indexing stays within the original byte buffer.
    std::size_t left = i;
    while (left > 0 && physical_flag(s, n, left - 1)) --left;
    if (left > 0 && word_byte(s[left - 1])) flags &= ~token_begin;
    std::size_t right = i + 1;
    while (right < n && physical_flag(s, n, right)) ++right;
    if (right < n && word_byte(s[right])) flags &= ~token_end;
    return flags;
}

#undef CXC_SPLICE_HD
} // namespace line_splice_detail

} } // namespace cxc::gpu_compile

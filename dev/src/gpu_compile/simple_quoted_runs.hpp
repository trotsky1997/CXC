#pragma once

#include "lexical_state_columns.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace cxc { namespace gpu_compile {

// Half-open physical byte offsets, including both quote characters.
using SimpleQuotedRun = std::pair<std::uint32_t, std::uint32_t>;

struct SimpleQuotedRuns {
    std::vector<SimpleQuotedRun> runs;
};

// Only ordinary, unescaped printable ASCII literals are included. Prefixes
// and suffixes remain outside the returned bounds. These are lexer hints.
Outcome<SimpleQuotedRuns> simple_quoted_runs_cpu(
    const std::string& source, const LexicalStateColumns& columns);
Outcome<SimpleQuotedRuns> simple_quoted_runs_gpu(
    const std::string& source, const LexicalStateColumns& columns);
Outcome<SimpleQuotedRuns> simple_quoted_runs(
    const std::string& source, const LexicalStateColumns& columns, Device requested);

namespace simple_quoted_detail {

#ifdef __CUDACC__
#define CXC_QUOTED_HD __host__ __device__
#else
#define CXC_QUOTED_HD
#endif

// Return the exclusive endpoint for an opening quote, or zero if this byte
// cannot be the beginning of a supported literal. raw_limit is the first
// reported raw-string offset, or the source size when none was reported.
// Both delimiters and every interior byte must have the same lexical color.
CXC_QUOTED_HD inline std::uint32_t candidate_end(
    const char* source, const LexicalState* states, std::size_t size,
    std::size_t raw_limit, std::size_t i) noexcept {
    if (i >= size || i >= raw_limit) return 0;
    const char quote = source[i];
    if (quote != '"' && quote != '\'') return 0;
    const auto color = quote == '"' ? LexicalState::string_literal
                                     : LexicalState::character_literal;
    if (states[i] != color) return 0;

    // Adjacent literals can have identical coloring. Recover delimiter roles
    // from the start of this colored span, honoring escaped quote characters.
    std::size_t start = i;
    while (start > 0 && states[start - 1] == color) --start;
    if (source[start] != quote) return 0;
    bool inside = false;
    for (std::size_t p = start; p < i; ++p) {
        if (inside && source[p] == '\\') {
            if (p + 1 >= i) return 0;
            ++p;
        } else if (source[p] == quote) {
            inside = !inside;
        }
    }
    if (inside) return 0;

    for (std::size_t p = i + 1; p < size && p < raw_limit; ++p) {
        if (states[p] != color) return 0;
        const unsigned char c = static_cast<unsigned char>(source[p]);
        if (c == static_cast<unsigned char>(quote))
            return static_cast<std::uint32_t>(p + 1);
        // Reject escapes, trigraph candidates, newlines, controls and all
        // non-ASCII bytes, including bytes requiring source translation.
        if (c < 0x20 || c > 0x7e || c == '\\' || c == '?') return 0;
    }
    return 0;
}

#undef CXC_QUOTED_HD

bool validate_input(const std::string& source, const LexicalStateColumns& columns,
                    std::size_t& raw_limit, std::string& error);

// Collect per-byte exclusive endpoints in physical order.
bool collect_runs(const std::vector<std::uint32_t>& ends, SimpleQuotedRuns& result);

} // namespace simple_quoted_detail
} } // namespace cxc::gpu_compile

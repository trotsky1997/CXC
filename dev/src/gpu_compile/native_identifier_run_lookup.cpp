#include "native_identifier_run_lookup.hpp"

#include <algorithm>
#include <cstdint>
#include <utility>

namespace cxc { namespace gpu_compile {
namespace {

bool ascii_identifier_byte(unsigned char ch) noexcept {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
           ch == '_' || (ch >= '0' && ch <= '9');
}

bool ascii_letter_or_underscore(unsigned char ch) noexcept {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '_';
}

bool is_quote(unsigned char ch) noexcept {
    return ch == '\'' || ch == '"';
}

bool is_number_continuation(unsigned char ch) noexcept {
    // These can extend a preprocessing number or turn an adjacent spelling
    // into a user-defined literal suffix. Keep the hint conservative.
    return (ch >= '0' && ch <= '9') || ch == '\'' || ch == '.';
}

bool is_line_splice_at(const std::string& source, std::size_t at) noexcept {
    if (at >= source.size() || source[at] != '\\' || at + 1 >= source.size())
        return false;
    if (source[at + 1] == '\n') return true;
    return source[at + 1] == '\r' && at + 2 < source.size() &&
           source[at + 2] == '\n';
}

bool has_high_bit(unsigned char ch) noexcept { return ch >= 0x80; }

} // namespace

NativeIdentifierRunLookup::NativeIdentifierRunLookup(std::string source,
                                                       IdentifierRuns runs)
    : source_(std::move(source)), runs_(std::move(runs)) {}

bool NativeIdentifierRunLookup::is_safe_run(const IdentifierRun& run) const noexcept {
    if (run.begin >= run.end || run.end > source_.size() ||
        run.end > runs_.byte_count)
        return false;

    // The GPU stage deliberately supplies candidate parts, not lexer grammar.
    // Accept only a contiguous, ordinary ASCII identifier spelling.
    const auto* bytes = reinterpret_cast<const unsigned char*>(source_.data());
    if (!ascii_letter_or_underscore(bytes[run.begin])) return false;
    for (std::size_t i = run.begin; i < run.end; ++i) {
        if (!ascii_identifier_byte(bytes[i])) return false;
    }

    // Reject spelling boundaries whose interpretation can depend on a
    // neighboring token, escape, literal, preprocessing number, or splice.
    if (run.begin > 0) {
        const unsigned char before = bytes[run.begin - 1];
        if (before == '\\' || has_high_bit(before) || is_quote(before) ||
            is_number_continuation(before) ||
            ascii_identifier_byte(before) || is_line_splice_at(source_, run.begin - 1))
            return false;
    }
    if (run.end < source_.size()) {
        const unsigned char after = bytes[run.end];
        if (after == '\\' || has_high_bit(after) || is_quote(after) ||
            is_number_continuation(after) || ascii_identifier_byte(after) ||
            is_line_splice_at(source_, run.end))
            return false;
    }
    return true;
}

bool NativeIdentifierRunLookup::find(std::size_t physical_start,
                                     std::string_view& candidate) const noexcept {
    candidate = std::string_view{};
    if (physical_start >= source_.size() || physical_start >= runs_.byte_count)
        return false;

    // Runs are emitted in source order by identifier_runs_cpu/gpu. lower_bound
    // keeps lookup logarithmic without building a second, non-owning index.
    const auto it = std::lower_bound(
        runs_.runs.begin(), runs_.runs.end(), physical_start,
        [](const IdentifierRun& run, std::size_t offset) { return run.begin < offset; });
    if (it == runs_.runs.end() || it->begin != physical_start || !is_safe_run(*it))
        return false;

    candidate = std::string_view(source_.data() + it->begin, it->end - it->begin);
    return true;
}

} } // namespace cxc::gpu_compile

#pragma once

#include "repl_history.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace cxc { namespace interpret {

// Byte offsets use half-open [begin, end) ranges into the owned source text.
struct ReplHistoryMatch {
    ReplHistoryEntry entry;
    std::size_t begin = 0;
    std::size_t end = 0;
};

class ReplHistorySearch {
public:
    // Search retained entries newest first. Matches are literal, case-sensitive
    // substring matches in source. Returned entries own their strings.
    static std::vector<ReplHistoryMatch> substring(
        const ReplHistory& history, std::string_view query,
        std::size_t max_results);

    // Return an owned copy of the retained entry with this ID, if present.
    static std::optional<ReplHistoryEntry> by_id(
        const ReplHistory& history, std::uint64_t id);
};

} } // namespace cxc::interpret

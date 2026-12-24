#pragma once

#include "repl_history.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace cxc { namespace interpret {

// Inclusive bounds on entry IDs. A reversed range matches nothing.
struct ReplHistoryRange {
    std::uint64_t first = 0;
    std::uint64_t last = 0;
};

class ReplHistoryRangeSelection {
public:
    // Select entries whose IDs fall in any supplied range and whose source
    // starts with prefix. Preserve input order and repeated input entries.
    // Overlapping ranges do not duplicate an input entry. Empty ranges select
    // nothing, and an empty prefix matches every source. Return owned copies
    // of at most max_results entries.
    static std::vector<ReplHistoryEntry> select(
        const std::vector<ReplHistoryEntry>& entries,
        const std::vector<ReplHistoryRange>& ranges,
        std::string_view prefix, std::size_t max_results);
};

} } // namespace cxc::interpret

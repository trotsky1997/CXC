#include "repl_history_range.hpp"

namespace cxc { namespace interpret {

std::vector<ReplHistoryEntry> ReplHistoryRangeSelection::select(
    const std::vector<ReplHistoryEntry>& entries,
    const std::vector<ReplHistoryRange>& ranges,
    std::string_view prefix, std::size_t max_results) {
    std::vector<ReplHistoryEntry> result;
    if (max_results == 0 || ranges.empty()) return result;

    for (const auto& entry : entries) {
        const std::string_view source(entry.source);
        if (source.size() < prefix.size() ||
            source.substr(0, prefix.size()) != prefix) continue;

        for (const auto& range : ranges) {
            if (range.first <= entry.id && entry.id <= range.last) {
                result.push_back(entry);
                break;
            }
        }
        if (result.size() == max_results) break;
    }
    return result;
}

} } // namespace cxc::interpret

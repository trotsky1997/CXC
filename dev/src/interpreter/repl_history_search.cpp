#include "repl_history_search.hpp"

#include <algorithm>
#include <string>

namespace cxc { namespace interpret {

std::vector<ReplHistoryMatch> ReplHistorySearch::substring(
    const ReplHistory& history, std::string_view query, std::size_t max_results) {
    std::vector<ReplHistoryMatch> result;
    if (max_results == 0) return result;

    // A query view may point into storage owned by history; keep the query
    // stable while constructing independent result copies.
    const std::string owned_query(query);
    const std::vector<ReplHistoryEntry> entries =
        history.reverse_prefix(std::string_view{}, history.size());
    result.reserve(std::min(max_results, entries.size()));

    for (const ReplHistoryEntry& entry : entries) {
        if (result.size() == max_results) break;
        const std::size_t offset = entry.source.find(owned_query);
        if (offset != std::string::npos) {
            result.push_back(ReplHistoryMatch{entry, offset,
                                              offset + owned_query.size()});
        }
    }
    return result;
}

std::optional<ReplHistoryEntry> ReplHistorySearch::by_id(
    const ReplHistory& history, std::uint64_t id) {
    const std::vector<ReplHistoryEntry> entries =
        history.reverse_prefix(std::string_view{}, history.size());
    for (const ReplHistoryEntry& entry : entries) {
        if (entry.id == id) return entry;
    }
    return std::nullopt;
}

} } // namespace cxc::interpret

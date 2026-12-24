#include "repl_history.hpp"

#include <algorithm>
#include <limits>

namespace cxc { namespace interpret {

ReplHistory::ReplHistory(std::size_t max_entries, std::size_t max_bytes)
    : max_entries_(max_entries), max_bytes_(max_bytes) {}

Result<std::uint64_t> ReplHistory::append(
    std::string_view source, std::optional<std::string_view> displayed,
    std::optional<ErrorCode> error_category) {
    if (displayed && error_category)
        return Result<std::uint64_t>::failure(ErrorCode::malformed,
                                              "history entry cannot contain both result and error");
    if (next_id_ == 0)
        return Result<std::uint64_t>::failure(ErrorCode::limit, "history id space exhausted");

    const std::size_t display_bytes = displayed ? displayed->size() : 0;
    if (source.size() > max_bytes_ || display_bytes > max_bytes_ - source.size())
        return Result<std::uint64_t>::failure(ErrorCode::limit, "history entry exceeds byte limit");
    const std::size_t entry_bytes = source.size() + display_bytes;
    if (max_entries_ == 0 || max_bytes_ == 0)
        return Result<std::uint64_t>::failure(ErrorCode::limit, "history capacity is zero");

    while (!entries_.empty() &&
           (entries_.size() >= max_entries_ || bytes_ > max_bytes_ - entry_bytes)) {
        bytes_ -= entries_.front().source.size();
        if (entries_.front().displayed) bytes_ -= entries_.front().displayed->size();
        entries_.erase(entries_.begin());
    }

    ReplHistoryEntry entry;
    entry.id = next_id_;
    entry.source.assign(source.data(), source.size());
    if (displayed) entry.displayed = std::string(*displayed);
    entry.error_category = error_category;
    entries_.push_back(std::move(entry));
    bytes_ += entry_bytes;

    const std::uint64_t assigned = next_id_;
    if (next_id_ == std::numeric_limits<std::uint64_t>::max()) next_id_ = 0;
    else ++next_id_;
    return Result<std::uint64_t>::success(assigned);
}

void ReplHistory::clear() noexcept {
    entries_.clear();
    bytes_ = 0;
}

std::vector<ReplHistoryEntry> ReplHistory::reverse_prefix(
    std::string_view prefix, std::size_t max_results) const {
    std::vector<ReplHistoryEntry> result;
    if (max_results == 0) return result;
    result.reserve(std::min(max_results, entries_.size()));
    for (auto it = entries_.rbegin(); it != entries_.rend() && result.size() < max_results; ++it) {
        if (it->source.size() >= prefix.size() &&
            std::string_view(it->source).substr(0, prefix.size()) == prefix)
            result.push_back(*it);
    }
    return result;
}

} } // namespace cxc::interpret

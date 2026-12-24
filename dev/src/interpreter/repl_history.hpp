#pragma once

#include "scalar.hpp"
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cxc { namespace interpret {

struct ReplHistoryEntry {
    std::uint64_t id = 0;
    std::string source;
    std::optional<std::string> displayed;
    std::optional<ErrorCode> error_category;
};

class ReplHistory {
    std::size_t max_entries_;
    std::size_t max_bytes_;
    std::size_t bytes_ = 0;
    std::uint64_t next_id_ = 1;
    std::vector<ReplHistoryEntry> entries_;

public:
    ReplHistory(std::size_t max_entries, std::size_t max_bytes);

    // Stores source and at most one of displayed result or error category.
    // The byte limit counts source and displayed text bytes, not object overhead.
    Result<std::uint64_t> append(std::string_view source,
                                 std::optional<std::string_view> displayed = std::nullopt,
                                 std::optional<ErrorCode> error_category = std::nullopt);

    void clear() noexcept;

    // Returns matching entries newest first, up to max_results.
    std::vector<ReplHistoryEntry> reverse_prefix(std::string_view prefix,
                                                 std::size_t max_results) const;

    std::size_t size() const noexcept { return entries_.size(); }
    std::size_t bytes() const noexcept { return bytes_; }
    std::size_t max_entries() const noexcept { return max_entries_; }
    std::size_t max_bytes() const noexcept { return max_bytes_; }
};

} } // namespace cxc::interpret

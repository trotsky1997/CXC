#pragma once

#include "repl_history.hpp"

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cxc::interpret {

// A bookmark owns its entries in original submission order.
struct ReplBookmark {
    std::string name;
    std::vector<ReplHistoryEntry> entries;
};

// Commands contain the original source bytes, ready for an explicit caller
// decision about whether and how to submit them to a session.
struct ReplReplayPlan {
    std::string bookmark_name;
    std::vector<std::string> commands;
};

enum class ReplBookmarkSaveResult { saved, duplicate_name, empty_name };

class ReplBookmarks {
public:
    // Capture the currently retained history. Names are case-sensitive.
    // An existing name is left unchanged on duplicate_name.
    ReplBookmarkSaveResult save(std::string_view name, const ReplHistory& history);

    // Replace an existing snapshot. Returns false if the name is missing.
    bool replace(std::string_view name, const ReplHistory& history);

    // Returned snapshots and plans own their text independently of this store.
    // A missing name returns nullopt. An empty history produces an empty plan.
    std::optional<ReplBookmark> get(std::string_view name) const;
    std::optional<ReplReplayPlan> restore(std::string_view name) const;

    bool erase(std::string_view name);
    void clear() noexcept { bookmarks_.clear(); }
    std::size_t size() const noexcept { return bookmarks_.size(); }
    std::vector<std::string> names() const;

private:
    std::map<std::string, ReplBookmark, std::less<>> bookmarks_;
};

} // namespace cxc::interpret

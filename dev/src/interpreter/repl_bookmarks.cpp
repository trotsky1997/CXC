#include "repl_bookmarks.hpp"

#include <algorithm>
#include <utility>

namespace cxc::interpret {
namespace {

ReplBookmark capture_bookmark(std::string_view name, const ReplHistory& history) {
    ReplBookmark bookmark;
    bookmark.name = std::string(name);
    bookmark.entries = history.reverse_prefix("", history.size());
    std::reverse(bookmark.entries.begin(), bookmark.entries.end());
    return bookmark;
}

} // namespace

ReplBookmarkSaveResult ReplBookmarks::save(std::string_view name,
                                           const ReplHistory& history) {
    if (name.empty()) return ReplBookmarkSaveResult::empty_name;
    if (bookmarks_.find(name) != bookmarks_.end())
        return ReplBookmarkSaveResult::duplicate_name;

    auto bookmark = capture_bookmark(name, history);
    auto key = bookmark.name;
    bookmarks_.emplace(std::move(key), std::move(bookmark));
    return ReplBookmarkSaveResult::saved;
}

bool ReplBookmarks::replace(std::string_view name, const ReplHistory& history) {
    auto it = bookmarks_.find(name);
    if (it == bookmarks_.end()) return false;
    auto bookmark = capture_bookmark(it->first, history);
    it->second = std::move(bookmark);
    return true;
}

std::optional<ReplBookmark> ReplBookmarks::get(std::string_view name) const {
    const auto it = bookmarks_.find(name);
    if (it == bookmarks_.end()) return std::nullopt;
    return it->second;
}

std::optional<ReplReplayPlan> ReplBookmarks::restore(std::string_view name) const {
    const auto it = bookmarks_.find(name);
    if (it == bookmarks_.end()) return std::nullopt;

    ReplReplayPlan plan;
    plan.bookmark_name = it->second.name;
    plan.commands.reserve(it->second.entries.size());
    for (const auto& entry : it->second.entries)
        plan.commands.push_back(entry.source);
    return plan;
}

bool ReplBookmarks::erase(std::string_view name) {
    const auto it = bookmarks_.find(name);
    if (it == bookmarks_.end()) return false;
    bookmarks_.erase(it);
    return true;
}

std::vector<std::string> ReplBookmarks::names() const {
    std::vector<std::string> result;
    result.reserve(bookmarks_.size());
    for (const auto& item : bookmarks_) result.push_back(item.first);
    return result;
}

} // namespace cxc::interpret

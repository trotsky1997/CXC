#include "repl_bookmarks.hpp"

#include <cstdlib>
#include <string>
#include <vector>

namespace {

void require_bookmark_test(bool condition) {
    if (!condition) std::abort();
}

using namespace cxc::interpret;

void test_bookmark_snapshots_and_replay() {
    ReplHistory history(10, 4096);
    ReplBookmarks bookmarks;
    const std::string first = "  i32 x = 1; // original\n";
    const std::string second = "x += 2;\n";
    const std::string third = "x / 0;";

    (void)history.append(first, "1");
    (void)history.append(second);
    (void)history.append(third);
    require_bookmark_test(history.size() == 3);
    require_bookmark_test(bookmarks.save("session", history) == ReplBookmarkSaveResult::saved);

    auto snapshot = bookmarks.get("session");
    auto plan = bookmarks.restore("session");
    require_bookmark_test(snapshot.has_value() && plan.has_value());
    require_bookmark_test(snapshot->name == "session" && snapshot->entries.size() == 3);
    require_bookmark_test(snapshot->entries[0].source == first);
    require_bookmark_test(snapshot->entries[0].displayed == std::optional<std::string>("1"));
    require_bookmark_test(snapshot->entries[0].id < snapshot->entries[1].id);
    require_bookmark_test(plan->bookmark_name == "session");
    require_bookmark_test(plan->commands == std::vector<std::string>({first, second, third}));

    history.clear();
    (void)history.append("new input");
    require_bookmark_test(bookmarks.save("session", history) == ReplBookmarkSaveResult::duplicate_name);
    require_bookmark_test(bookmarks.restore("session")->commands == plan->commands);
    require_bookmark_test(bookmarks.replace("session", history));
    require_bookmark_test(bookmarks.restore("session")->commands == std::vector<std::string>({"new input"}));
    require_bookmark_test(bookmarks.erase("session"));
    require_bookmark_test(!bookmarks.restore("session"));
    require_bookmark_test(plan->commands == std::vector<std::string>({first, second, third}));
    require_bookmark_test(snapshot->entries[0].source == first);
}

void test_bookmark_names_and_missing_behavior() {
    ReplHistory history(4, 128);
    ReplBookmarks bookmarks;
    require_bookmark_test(bookmarks.save("", history) == ReplBookmarkSaveResult::empty_name);
    require_bookmark_test(!bookmarks.get("missing"));
    require_bookmark_test(!bookmarks.replace("missing", history));
    require_bookmark_test(!bookmarks.erase("missing"));
    require_bookmark_test(bookmarks.save("b", history) == ReplBookmarkSaveResult::saved);
    require_bookmark_test(bookmarks.save("A", history) == ReplBookmarkSaveResult::saved);
    require_bookmark_test(bookmarks.save("a", history) == ReplBookmarkSaveResult::saved);
    require_bookmark_test(bookmarks.names() == std::vector<std::string>({"A", "a", "b"}));
    const auto empty = bookmarks.restore("a");
    require_bookmark_test(empty.has_value() && empty->commands.empty());
    bookmarks.clear();
    require_bookmark_test(bookmarks.size() == 0);
    require_bookmark_test(empty->bookmark_name == "a");
}

void test_bookmark_retained_history_and_owned_bytes() {
    ReplHistory history(2, 1024);
    ReplBookmarks bookmarks;
    std::string source("a\0b\n", 4);
    (void)history.append("evicted");
    (void)history.append(source);
    (void)history.append("last");
    require_bookmark_test(history.size() == 2);
    require_bookmark_test(bookmarks.save("retained", history) == ReplBookmarkSaveResult::saved);
    const auto original = source;
    source.assign("changed");
    history.clear();
    auto plan = bookmarks.restore("retained");
    require_bookmark_test(plan.has_value());
    require_bookmark_test(plan->commands == std::vector<std::string>({original, "last"}));
    plan->commands[0] = "modified";
    require_bookmark_test(bookmarks.restore("retained")->commands[0] == original);
}

} // namespace

int main() {
    test_bookmark_snapshots_and_replay();
    test_bookmark_names_and_missing_behavior();
    test_bookmark_retained_history_and_owned_bytes();
}

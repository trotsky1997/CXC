#include "repl_history_range.hpp"

#include <cassert>
#include <gtest/gtest.h>
#include <limits>
#include <string>
#include <vector>

namespace cxc { namespace interpret {

// Source-only unit checks. The project test runner may call this function.
TEST(ReplHistoryRange, Selection) {
    std::vector<ReplHistoryEntry> entries{
        {7, "alpha", std::string("42"), std::nullopt},
        {2, "alpine", std::nullopt, std::nullopt},
        {5, "beta", std::nullopt, std::nullopt},
        {7, "alpha", std::string("42"), std::nullopt}
    };
    using Selection = ReplHistoryRangeSelection;
    const std::vector<ReplHistoryRange> ranges{{2, 5}, {7, 7}, {4, 7}};

    auto selected = Selection::select(entries, ranges, "al", 10);
    assert(selected.size() == 3);
    assert(selected[0].id == 7 && selected[1].id == 2 && selected[2].id == 7);
    assert(selected[0].source == "alpha" && selected[0].displayed == "42");
    selected[0].source = "changed";
    assert(entries[0].source == "alpha");
    assert(selected[2].source == "alpha");

    selected = Selection::select(entries, ranges, "", 2);
    assert(selected.size() == 2 && selected[0].id == 7 && selected[1].id == 2);
    selected = Selection::select(entries, {{2, 5}}, "", 10);
    assert(selected.size() == 2 && selected[0].id == 2 && selected[1].id == 5);
    assert(Selection::select(entries, ranges, "Al", 10).empty());
    assert(Selection::select(entries, ranges, "pha", 10).empty());
    assert(Selection::select(entries, ranges, "alphabet", 10).empty());
    assert(Selection::select(entries, ranges, "", 0).empty());
    assert(Selection::select(entries, {}, "", 10).empty());
    assert(Selection::select({}, ranges, "", 10).empty());
    assert(Selection::select(entries, {{9, 3}, {20, 30}}, "", 10).empty());

    const auto largest = std::numeric_limits<std::uint64_t>::max();
    entries.push_back({largest, "last", std::nullopt, std::nullopt});
    selected = Selection::select(entries, {{largest, largest}}, "last", 1);
    assert(selected.size() == 1 && selected[0].id == largest);

    entries.push_back({0, std::string("a\0b", 3), std::nullopt, std::nullopt});
    selected = Selection::select(entries, {{0, 0}}, std::string_view("a\0", 2), 1);
    assert(selected.size() == 1 && selected[0].source.size() == 3);
}

} } // namespace cxc::interpret

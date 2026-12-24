#include "repl_history_search.hpp"

#include <cassert>
#include <gtest/gtest.h>
#include <string>
#include <string_view>

namespace cxc { namespace interpret { namespace {

TEST(FeatureWave29, repl_history_search) {
    ReplHistory history(4, 128);
    auto first = history.append("let value = 12;", std::string_view("12"));
    auto second = history.append("print(value);", std::nullopt, ErrorCode::malformed);
    auto third = history.append("value = value + 1;");
    assert(first && second && third);

    const auto matches = ReplHistorySearch::substring(history, "value", 8);
    assert(matches.size() == 3);
    assert(matches[0].entry.id == third.value.value());
    assert(matches[0].begin == 0 && matches[0].end == 5);
    assert(matches[1].entry.id == second.value.value());
    assert(matches[1].begin == 6 && matches[1].end == 11);
    assert(matches[2].entry.id == first.value.value());
    assert(matches[2].begin == 4 && matches[2].end == 9);

    const auto limited = ReplHistorySearch::substring(history, "value", 1);
    assert(limited.size() == 1 && limited.front().entry.id == third.value.value());
    assert(ReplHistorySearch::substring(history, "missing", 8).empty());
    assert(ReplHistorySearch::substring(history, "", 2).size() == 2);

    const auto found = ReplHistorySearch::by_id(history, second.value.value());
    assert(found && found->source == "print(value);");
    assert(found->error_category == ErrorCode::malformed);
    assert(!ReplHistorySearch::by_id(history, 999));

    // Results own their data and remain valid after history is cleared.
    const auto owned = ReplHistorySearch::substring(history, "print", 1);
    history.clear();
    assert(owned.size() == 1 && owned.front().entry.source == "print(value);");
    assert(!ReplHistorySearch::by_id(history, first.value.value()));
}

} } } // namespace cxc::interpret

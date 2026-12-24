#include "repl_completion.hpp"
#include "repl.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <limits>
#include <string>
#include <vector>

namespace cxc::interpret {
namespace {

const ReplCompletionCandidate* find_candidate(
    const std::vector<ReplCompletionCandidate>& candidates, const std::string& text) {
    const auto it = std::find_if(candidates.begin(), candidates.end(),
        [&](const ReplCompletionCandidate& candidate) { return candidate.text == text; });
    return it == candidates.end() ? nullptr : &*it;
}

TEST(ReplCompletion, CapturesActualDeclarationsWithoutSubmittingCommands) {
    Session session;
    session.submit("int alpha = 3;");
    session.submit("int twice(int x) { return x + x; }");
    ASSERT_EQ(session.variables().count("alpha"), 1u);
    ASSERT_EQ(session.functions().count("twice"), 1u);
    const auto history_size = session.history().size();
    const ReplCompletionSnapshot snapshot(session);
    const auto variables = snapshot.complete("al", 2);
    const auto functions = snapshot.complete("tw", 2);
    const auto* variable = find_candidate(variables, "alpha");
    const auto* function = find_candidate(functions, "twice");
    ASSERT_NE(variable, nullptr);
    ASSERT_NE(function, nullptr);
    EXPECT_EQ(variable->kind, ReplCompletionKind::variable);
    EXPECT_EQ(function->kind, ReplCompletionKind::function);
    EXPECT_EQ(session.history().size(), history_size);
    EXPECT_EQ(session.variables().size(), 1u);
    EXPECT_EQ(session.functions().size(), 1u);
}

TEST(ReplCompletion, SnapshotOwnsNamesAcrossResetAndNewDeclarations) {
    Session session;
    session.submit("int alpha = 3;");
    ASSERT_EQ(session.variables().count("alpha"), 1u);
    const ReplCompletionSnapshot before(session);
    session.reset();
    session.submit("int alpine = 4;");
    ASSERT_EQ(session.variables().count("alpine"), 1u);
    const ReplCompletionSnapshot after(session);
    const auto old_names = before.complete("al", 2);
    const auto new_names = after.complete("al", 2);
    EXPECT_NE(find_candidate(old_names, "alpha"), nullptr);
    EXPECT_EQ(find_candidate(old_names, "alpine"), nullptr);
    EXPECT_EQ(find_candidate(new_names, "alpha"), nullptr);
    EXPECT_NE(find_candidate(new_names, "alpine"), nullptr);
}

TEST(ReplCompletion, MatchesKeywordsAndReturnsStableLexicalOrder) {
    Session session;
    session.submit("int zebra = 1;");
    session.submit("int apple = 2;");
    const ReplCompletionSnapshot snapshot(session);
    const auto keywords = snapshot.complete("wh", 2);
    ASSERT_NE(find_candidate(keywords, "while"), nullptr);
    EXPECT_EQ(find_candidate(keywords, "while")->kind, ReplCompletionKind::keyword);
    const auto all = snapshot.complete("", 0);
    ASSERT_NE(find_candidate(all, "apple"), nullptr);
    ASSERT_NE(find_candidate(all, "zebra"), nullptr);
    EXPECT_TRUE(std::is_sorted(all.begin(), all.end(),
        [](const ReplCompletionCandidate& a, const ReplCompletionCandidate& b) {
            return a.text < b.text;
        }));
    for (std::size_t i = 1; i < all.size(); ++i) EXPECT_NE(all[i - 1].text, all[i].text);
    EXPECT_TRUE(snapshot.complete("WH", 2).empty());
}

TEST(ReplCompletion, ReplacesWholeIdentifierAroundCursor) {
    Session session;
    session.submit("int alpha = 1;");
    const ReplCompletionSnapshot snapshot(session);
    const auto candidates = snapshot.complete("x + alZZ + y", 6);
    const auto* candidate = find_candidate(candidates, "alpha");
    ASSERT_NE(candidate, nullptr);
    EXPECT_EQ(candidate->begin, 4u);
    EXPECT_EQ(candidate->end, 8u);
    std::string edited = "x + alZZ + y";
    edited.replace(candidate->begin, candidate->end - candidate->begin, candidate->text);
    EXPECT_EQ(edited, "x + alpha + y");
}

TEST(ReplCompletion, HandlesEmptyPrefixBoundsAndNumericWords) {
    Session session;
    session.submit("int _item2 = 1;");
    const ReplCompletionSnapshot snapshot(session);
    const auto at_start = snapshot.complete("_item2", 0);
    const auto* item = find_candidate(at_start, "_item2");
    ASSERT_NE(item, nullptr);
    EXPECT_EQ(item->begin, 0u);
    EXPECT_EQ(item->end, 6u);
    const auto beyond_end = snapshot.complete("_it", std::numeric_limits<std::size_t>::max());
    item = find_candidate(beyond_end, "_item2");
    ASSERT_NE(item, nullptr);
    EXPECT_EQ(item->begin, 0u);
    EXPECT_EQ(item->end, 3u);
    EXPECT_TRUE(snapshot.complete("123abc", 5).empty());
    EXPECT_TRUE(snapshot.complete("no_such_prefix", 14).empty());
}

} // namespace
} // namespace cxc::interpret

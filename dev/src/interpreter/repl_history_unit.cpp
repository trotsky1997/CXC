// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
#include "repl_history.hpp"
namespace cxc::interpret {
TEST(InterpreterReplHistory, PrefixSearchIncludesTypedErrorsAndMonotonicIds) {
    ReplHistory history(2, 32);
    auto first = history.append("value(1)", std::string_view("1"));
    auto second = history.append("value(2)", std::nullopt, ErrorCode::type);
    ASSERT_TRUE(first);
    ASSERT_TRUE(second);
    EXPECT_EQ(*first, 1u);
    EXPECT_EQ(*second, 2u);
    auto entries = history.reverse_prefix("value(", 10);
    ASSERT_EQ(entries.size(), 2u);
    EXPECT_EQ(entries.front().id, 2u);
    EXPECT_EQ(entries.front().error_category, ErrorCode::type);
    EXPECT_EQ(entries.back().displayed, "1");
    ASSERT_TRUE(history.append("value(3)"));
    EXPECT_TRUE(history.reverse_prefix("value(1)", 1).empty());
    history.clear();
    EXPECT_EQ(history.bytes(), 0u);
    auto after_clear = history.append("again");
    ASSERT_TRUE(after_clear);
    EXPECT_EQ(*after_clear, 4u);
}
TEST(InterpreterReplHistory, InvalidOrOversizedEntryDoesNotEvictAcceptedHistory) {
    ReplHistory history(2, 16);
    ASSERT_TRUE(history.append("kept"));
    auto invalid = history.append("bad", std::string_view("result"), ErrorCode::syntax);
    EXPECT_FALSE(invalid);
    EXPECT_EQ(invalid.error.code, ErrorCode::malformed);
    const std::string large(17, 'x');
    auto oversized = history.append(large);
    EXPECT_FALSE(oversized);
    EXPECT_EQ(oversized.error.code, ErrorCode::limit);
    EXPECT_EQ(history.size(), 1u);
    EXPECT_EQ(history.reverse_prefix("kept", 1).size(), 1u);
}
TEST(InterpreterReplHistory, SessionStoresAcceptedAndRejectedInputAndResetsBoth) {
    Session session;
    ASSERT_TRUE(session.submit("int kept = 42;"));
    EXPECT_FALSE(session.submit("missing"));
    auto entries = session.history().reverse_prefix("", 10);
    ASSERT_EQ(entries.size(), 2u);
    EXPECT_EQ(entries.front().error_category, ErrorCode::missing_symbol);
    session.reset();
    EXPECT_EQ(session.history().size(), 0u);
}
}


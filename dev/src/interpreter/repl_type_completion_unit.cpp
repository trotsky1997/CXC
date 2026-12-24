#include "repl_type_completion.hpp"
#include "repl_completion.hpp"

#include <gtest/gtest.h>
#include <string>

namespace cxc::interpret {
namespace {

TEST(ReplTypeCompletion, OwnsAliasVariableAndFunctionMetadataAcrossReset) {
    Session session;
    ASSERT_TRUE(session.submit("using Count = int;"));
    ASSERT_TRUE(session.submit("Count total = 1;"));
    ASSERT_TRUE(session.submit("int add(Count left, int right) { return left + right; }"));
    const ReplTypeCompletionSnapshot snapshot(session);
    const ReplCompletionSnapshot normal(session);
    session.reset();

    const auto aliases = snapshot.complete("Cou", 3);
    ASSERT_EQ(aliases.size(), 1u);
    EXPECT_EQ(aliases[0].text, "Count");
    EXPECT_EQ(aliases[0].kind, ReplTypeCompletionKind::alias);
    EXPECT_TRUE(aliases[0].has_type);
    EXPECT_EQ(aliases[0].type, K::I32);
    const auto variables = snapshot.complete("tot", 3);
    ASSERT_EQ(variables.size(), 1u);
    EXPECT_EQ(variables[0].kind, ReplTypeCompletionKind::variable_type);
    EXPECT_EQ(variables[0].type, K::I32);
    const auto functions = snapshot.complete("ad", 2);
    ASSERT_EQ(functions.size(), 1u);
    EXPECT_TRUE(functions[0].has_signature);
    EXPECT_EQ(functions[0].result_type, K::I32);
    ASSERT_EQ(functions[0].parameters.size(), 2u);
    EXPECT_EQ(functions[0].parameters[0].name, "left");
    EXPECT_EQ(functions[0].parameters[0].type, K::I32);
    EXPECT_EQ(functions[0].parameters[1].name, "right");
    const auto normal_function = normal.complete("ad", 2);
    ASSERT_EQ(normal_function.size(), 1u);
    EXPECT_TRUE(normal_function[0].has_signature);
    EXPECT_EQ(normal_function[0].parameters[0].name, "left");
}

TEST(ReplTypeCompletion, ReplacesSuffixClampsCursorAndRejectsNumericWords) {
    Session session;
    ASSERT_TRUE(session.submit("using Count = int;"));
    const ReplTypeCompletionSnapshot completion(session);
    const auto middle = completion.complete("Couxx", 3);
    ASSERT_EQ(middle.size(), 1u);
    EXPECT_EQ(middle[0].begin, 0u);
    EXPECT_EQ(middle[0].end, 5u);
    const auto clamped = completion.complete("Cou", 99);
    ASSERT_EQ(clamped.size(), 1u);
    EXPECT_EQ(clamped[0].end, 3u);
    EXPECT_TRUE(completion.complete("123Cou", 6).empty());
    EXPECT_TRUE(completion.complete("x + 123Cou", 10).empty());
    const auto empty_prefix = completion.complete("", 0);
    ASSERT_EQ(empty_prefix.size(), 1u);
    EXPECT_EQ(empty_prefix[0].text, "Count");
}

TEST(ReplTypeCompletion, NormalCompletionDoesNotExecuteFunctionBodiesOrAddHistory) {
    Session session;
    ASSERT_TRUE(session.submit("int calls = 0;"));
    ASSERT_TRUE(session.submit("int bump() { calls += 1; return calls; }"));
    const auto history = session.history().size();
    const ReplCompletionSnapshot completion(session);
    const auto functions = completion.complete("bu", 2);
    ASSERT_EQ(functions.size(), 1u);
    EXPECT_TRUE(functions[0].has_signature);
    EXPECT_TRUE(functions[0].parameters.empty());
    EXPECT_EQ(session.history().size(), history);
    ASSERT_EQ(session.variables().count("calls"), 1u);
    EXPECT_EQ(signed_value(session.variables().at("calls").value), 0);
}
}
}

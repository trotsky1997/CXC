// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
namespace cxc::interpret {
using namespace test;
TEST(InterpreterReplSession, PersistentDeclarationAssignmentAndFunctionUseCurrentValues) {
    Session session;
    auto declared = session.submit("int x = 7;");
    ASSERT_TRUE(declared) << declared.error.message;
    auto function = session.submit("int twice(int n) { return n * 2; }");
    ASSERT_TRUE(function) << function.error.message;
    EXPECT_FALSE(function->has_value);
    ASSERT_TRUE(session.submit("x = x + 2;"));
    auto result = session.submit("twice(x)");
    ASSERT_TRUE(result) << result.error.message;
    EXPECT_TRUE(result->has_value);
    EXPECT_EQ(signed_value(result->value), 18);
    EXPECT_EQ(session.variables().size(), 1u);
    EXPECT_EQ(session.functions().size(), 1u);
}
TEST(InterpreterReplSession, RejectedInitializerAndAssignmentLeaveStateUsable) {
    Session session;
    ASSERT_TRUE(session.submit("int kept = 41;"));
    auto missing = session.submit("kept = unknown;");
    EXPECT_FALSE(missing);
    EXPECT_EQ(missing.error.code, ErrorCode::missing_symbol);
    auto result = session.submit("kept + 1");
    ASSERT_TRUE(result);
    EXPECT_EQ(signed_value(result->value), 42);
    EXPECT_FALSE(session.submit("int failed = missing;"));
    EXPECT_EQ(session.variables().count("failed"), 0u);
    session.reset();
    EXPECT_TRUE(session.variables().empty());
    EXPECT_TRUE(session.functions().empty());
    EXPECT_FALSE(session.submit("kept"));
}
TEST(InterpreterReplSession, RecursiveFunctionCanReturnAndCannotExceedCallBudget) {
    Session session;
    ASSERT_TRUE(session.submit("int factorial(int n) { return n < 2 ? 1 : n * factorial(n - 1); }"));
    auto factorial = session.submit("factorial(5)");
    ASSERT_TRUE(factorial) << factorial.error.message;
    EXPECT_EQ(signed_value(factorial->value), 120);
    ASSERT_TRUE(session.submit("int forever(int n) { return forever(n); }"));
    auto exhausted = session.submit("forever(0)");
    EXPECT_FALSE(exhausted);
    EXPECT_EQ(exhausted.error.code, ErrorCode::limit);
}
TEST(InterpreterReplSession, OwnsTextDeclarationsConcatenationAndScalarPostfixResults) {
    Session session;
    std::string source="std::string title = \"ab\";";
    ASSERT_TRUE(session.submit(source));
    source.assign(source.size(),'x');
    ASSERT_TRUE(session.submit("string empty;"));
    ASSERT_TRUE(session.submit("auto copied = title + \"c\";"));
    ASSERT_TRUE(session.submit("copied += \"!\";"));
    ASSERT_TRUE(session.submit("int length = copied.size();"));
    ASSERT_TRUE(session.submit("length += title.size();"));
    ASSERT_TRUE(session.submit("auto byte = copied[1];"));
    auto text=session.submit("copied");
    ASSERT_TRUE(text) << text.error.message;
    ASSERT_TRUE(text->has_value && text->text);
    EXPECT_EQ(text->text->bytes(),"abc!");
    EXPECT_EQ(session.texts().at("title").bytes(),"ab");
    EXPECT_TRUE(session.texts().at("empty").bytes().empty());
    EXPECT_EQ(session.variables().at("length").type,K::I32);
    EXPECT_EQ(signed_value(session.variables().at("length").value),6);
    EXPECT_EQ(signed_value(session.variables().at("byte").value),'b');
    auto combined=session.submit("(title + \"xy\").size() + copied[0]");
    ASSERT_TRUE(combined) << combined.error.message;
    EXPECT_EQ(signed_value(combined->value),101);
    ASSERT_TRUE(session.submit("auto number = 4 + 2;"));
    EXPECT_EQ(signed_value(session.variables().at("number").value),6);
    auto adjacent=session.submit("\"a\" \"b\"");
    ASSERT_TRUE(adjacent && adjacent->text);
    EXPECT_EQ(adjacent->text->bytes(),"ab");
}
TEST(InterpreterReplSession, TextErrorsKeepStoredValuesAndScalarShortCircuitRules) {
    Session session;
    ASSERT_TRUE(session.submit("string text = \"safe\";"));
    ASSERT_TRUE(session.submit("int index(int n) { return n; }"));
    auto byte=session.submit("text[index(1)]");
    ASSERT_TRUE(byte);
    EXPECT_EQ(signed_value(byte->value),'a');
    auto bounds=session.submit("text[99]");
    EXPECT_FALSE(bounds);
    EXPECT_EQ(bounds.error.code,ErrorCode::bounds);
    EXPECT_FALSE(session.submit("text = 3;"));
    EXPECT_FALSE(session.submit("text += 3;"));
    EXPECT_FALSE(session.submit("int impossible = text;"));
    EXPECT_EQ(session.texts().at("text").bytes(),"safe");
    EXPECT_EQ(session.variables().count("impossible"),0u);
    auto skipped=session.submit("false && text[99]");
    ASSERT_TRUE(skipped) << skipped.error.message;
    EXPECT_FALSE(truth(skipped->value));
    auto chosen=session.submit("true ? text[0] : text[99]");
    ASSERT_TRUE(chosen) << chosen.error.message;
    EXPECT_EQ(signed_value(chosen->value),'s');
    ASSERT_TRUE(session.submit("int forever(int n) { return forever(n); }"));
    auto budget=session.submit("text[forever(0)]");
    EXPECT_FALSE(budget);
    EXPECT_EQ(budget.error.code,ErrorCode::limit);
    EXPECT_EQ(session.texts().at("text").bytes(),"safe");
}
TEST(InterpreterReplSession, HistoryOwnsSourcesResultsAndErrorsAndResetClearsAllStores) {
    Session session;
    std::string declaration="string text = \"a\\0b\";";
    ASSERT_TRUE(session.submit(declaration));
    declaration.assign("changed");
    auto reply=session.submit("text");
    ASSERT_TRUE(reply && reply->text);
    const std::string owned(reply->text->bytes());
    EXPECT_EQ(owned,std::string("a\0b",3));
    EXPECT_FALSE(session.submit("text[-1]"));
    const auto entries=session.history().reverse_prefix("text",10);
    ASSERT_EQ(entries.size(),2u);
    EXPECT_EQ(entries.front().source,"text[-1]");
    ASSERT_TRUE(entries.front().error_category);
    EXPECT_EQ(*entries.front().error_category,ErrorCode::bounds);
    ASSERT_TRUE(entries.back().displayed);
    EXPECT_EQ(*entries.back().displayed,"\"a\\x00b\"");
    const auto declarations=session.history().reverse_prefix("string text",10);
    ASSERT_EQ(declarations.size(),1u);
    EXPECT_EQ(declarations.front().source,"string text = \"a\\0b\";");
    ASSERT_TRUE(session.submit("using Count = int;"));
    ASSERT_TRUE(session.submit("Count count = 1;"));
    ASSERT_TRUE(session.submit("Count identity(Count n) { return n; }"));
    session.reset();
    EXPECT_TRUE(session.variables().empty());
    EXPECT_TRUE(session.texts().empty());
    EXPECT_TRUE(session.functions().empty());
    EXPECT_TRUE(session.types().empty());
    EXPECT_EQ(session.history().size(),0u);
    EXPECT_EQ(reply->text->bytes(),owned);
    EXPECT_FALSE(session.submit("text"));
}
TEST(InterpreterReplSession, PersistentAliasesResolveParametersLocalsAndLoopInitializers) {
    Session session;
    ASSERT_TRUE(session.submit("using Count = int;"));
    ASSERT_TRUE(session.submit("using Total = Count;"));
    ASSERT_TRUE(session.submit("using Wide = long long;"));
    ASSERT_TRUE(session.submit("std::string word = \"abcd\";"));
    ASSERT_TRUE(session.submit("Count count = word.size();"));
    auto function=session.submit(
        "Total sum(Count n) { Total total = 0; "
        "for (Count i = 0; i < n; i++) { total += i; } "
        "do { total += 1; } while (false); "
        "while (n > 0) { n -= 1; if (n == 1) continue; total += 1; } "
        "return total; }");
    ASSERT_TRUE(function) << function.error.message;
    ASSERT_TRUE(session.submit("Wide widened(Count n) { Total local = sum(n); return local; }"));
    auto result=session.submit("widened(count)");
    ASSERT_TRUE(result) << result.error.message;
    EXPECT_EQ(result->value.kind,K::I64);
    EXPECT_EQ(signed_value(result->value),10);
    EXPECT_EQ(session.types().at("Count"),K::I32);
    EXPECT_EQ(session.types().at("Total"),K::I32);
    EXPECT_EQ(session.types().at("Wide"),K::I64);
    EXPECT_EQ(session.variables().at("count").type,K::I32);
    EXPECT_FALSE(session.submit("using Broken = Missing;"));
    EXPECT_FALSE(session.submit("using TextAlias = string;"));
    EXPECT_FALSE(session.submit("using word = int;"));
    EXPECT_FALSE(session.submit("int Count = 2;"));
    EXPECT_EQ(session.types().count("Broken"),0u);
    EXPECT_EQ(session.texts().at("word").bytes(),"abcd");
}
}


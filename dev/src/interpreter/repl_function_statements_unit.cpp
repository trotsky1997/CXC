// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"

namespace cxc::interpret {
using namespace test;

TEST(InterpreterReplFunctionStatements, PersistentCallsUseLexicalScopesAndAssignments) {
    Session session;
    ASSERT_TRUE(session.submit("int base = 10;"));
    auto fn = session.submit(
        "int adjust(int n) {"
        " int value = n + base;"
        " { int value = 3; value = value + 1; }"
        " if (n > 0) { value = value + 2; } else { value = value - 2; }"
        " return value; }"
    );
    ASSERT_TRUE(fn) << fn.error.message;
    EXPECT_FALSE(fn->has_value);
    auto positive = session.submit("adjust(5)");
    ASSERT_TRUE(positive) << positive.error.message;
    EXPECT_EQ(signed_value(positive->value), 17);
    auto negative = session.submit("adjust(-1)");
    ASSERT_TRUE(negative) << negative.error.message;
    EXPECT_EQ(signed_value(negative->value), 7);
    EXPECT_EQ(session.variables().count("value"), 0u);
    ASSERT_TRUE(session.submit("base = 20;"));
    auto updated = session.submit("adjust(5)");
    ASSERT_TRUE(updated);
    EXPECT_EQ(signed_value(updated->value), 27);
}

TEST(InterpreterReplFunctionStatements, NestedReturnsAndCallsPropagate) {
    Session session;
    ASSERT_TRUE(session.submit("long long twice(int x) { return x * 2; }"));
    ASSERT_TRUE(session.submit(
        "long long choose(int x) {"
        " if (x < 0) return twice(-x);"
        " else if (x == 0) { return 42; }"
        " { int y = x + 1; return twice(y); }"
        " return 0; }"));
    auto negative = session.submit("choose(-3)");
    ASSERT_TRUE(negative) << negative.error.message;
    EXPECT_EQ(signed_value(negative->value), 6);
    auto zero = session.submit("choose(0)");
    ASSERT_TRUE(zero);
    EXPECT_EQ(signed_value(zero->value), 42);
    auto positive = session.submit("choose(4)");
    ASSERT_TRUE(positive);
    EXPECT_EQ(positive->value.kind, K::I64);
    EXPECT_EQ(signed_value(positive->value), 10);
}

TEST(InterpreterReplFunctionStatements, ParseFailurePreservesExistingDefinitionAndVariables) {
    Session session;
    ASSERT_TRUE(session.submit("int saved = 9;"));
    ASSERT_TRUE(session.submit("int f(int x) { return x + 1; }"));
    auto bad = session.submit("int f(int x) { if (x) { return 3; } else { return ; } }");
    EXPECT_FALSE(bad);
    EXPECT_EQ(bad.error.code, ErrorCode::syntax);
    auto old = session.submit("f(saved)");
    ASSERT_TRUE(old);
    EXPECT_EQ(signed_value(old->value), 10);
    EXPECT_FALSE(session.submit("int loop(int x) { while (x) { x = x - 1; } break; return x; }"));
    EXPECT_EQ(session.functions().count("loop"), 0u);
}

TEST(InterpreterReplFunctionStatements, LocalLifetimeAndInitializationErrorsDoNotLeak) {
    Session session;
    ASSERT_TRUE(session.submit("int kept = 11;"));
    ASSERT_TRUE(session.submit("int uninit() { int x; return x; }"));
    auto uninit = session.submit("uninit()");
    EXPECT_FALSE(uninit);
    EXPECT_EQ(uninit.error.code, ErrorCode::uninitialized);
    ASSERT_TRUE(session.submit("int escaped() { { int hidden = 4; } return hidden; }"));
    auto escaped = session.submit("escaped()");
    EXPECT_FALSE(escaped);
    EXPECT_EQ(escaped.error.code, ErrorCode::missing_symbol);
    auto kept = session.submit("kept");
    ASSERT_TRUE(kept);
    EXPECT_EQ(signed_value(kept->value), 11);
    EXPECT_EQ(session.variables().size(), 1u);
}

TEST(InterpreterReplFunctionStatements, RecursiveStatementsShareCallAndStatementBudgets) {
    Session session;
    ASSERT_TRUE(session.submit(
        "int factorial(int n) { if (n < 2) return 1;"
        " int previous = factorial(n - 1); return n * previous; }"));
    auto factorial = session.submit("factorial(5)");
    ASSERT_TRUE(factorial) << factorial.error.message;
    EXPECT_EQ(signed_value(factorial->value), 120);
    ASSERT_TRUE(session.submit("int recurse(int n) { int copy = n; return recurse(copy); }"));
    auto exhausted = session.submit("recurse(0)");
    EXPECT_FALSE(exhausted);
    EXPECT_EQ(exhausted.error.code, ErrorCode::limit);
    auto again = session.submit("factorial(3)");
    ASSERT_TRUE(again);
    EXPECT_EQ(signed_value(again->value), 6);
}

TEST(InterpreterReplFunctionStatements, MissingReturnAndConversionsAreReported) {
    Session session;
    ASSERT_TRUE(session.submit("int partial(int n) { if (n) return 7; }"));
    auto missing = session.submit("partial(0)");
    EXPECT_FALSE(missing);
    EXPECT_EQ(missing.error.code, ErrorCode::uninitialized);
    ASSERT_TRUE(session.submit("bool flag(int n) { bool result = n; return result; }"));
    auto flag = session.submit("flag(4)");
    ASSERT_TRUE(flag);
    EXPECT_EQ(flag->value.kind, K::I1);
    EXPECT_TRUE(truth(flag->value));
    session.reset();
    EXPECT_TRUE(session.functions().empty());
}

TEST(InterpreterReplFunctionStatements, FiniteLoopsUseCurrentLocalsAndGlobals) {
    Session session;
    ASSERT_TRUE(session.submit("int step = 2;"));
    ASSERT_TRUE(session.submit(
        "int sum(int n) { int total = 0;"
        " while (n > 0) { total = total + n; n = n - step; }"
        " return total; }"));
    auto sum = session.submit("sum(6)");
    ASSERT_TRUE(sum) << sum.error.message;
    EXPECT_EQ(signed_value(sum->value), 12);
    auto zero = session.submit("sum(0)");
    ASSERT_TRUE(zero);
    EXPECT_EQ(signed_value(zero->value), 0);
    ASSERT_TRUE(session.submit("step = 3;"));
    auto updated = session.submit("sum(6)");
    ASSERT_TRUE(updated);
    EXPECT_EQ(signed_value(updated->value), 9);
    EXPECT_EQ(session.variables().count("total"), 0u);
}

TEST(InterpreterReplFunctionStatements, ReturnPropagatesFromNestedLoops) {
    Session session;
    ASSERT_TRUE(session.submit(
        "int search(int n) {"
        " while (n > 0) { int k = 3;"
        "  while (k > 0) { if (n == k) { return n + k; } k = k - 1; }"
        "  n = n - 1; } return 0; }"));
    auto found = session.submit("search(5)");
    ASSERT_TRUE(found) << found.error.message;
    EXPECT_EQ(signed_value(found->value), 6);
    auto missing = session.submit("search(0)");
    ASSERT_TRUE(missing);
    EXPECT_EQ(signed_value(missing->value), 0);
}

TEST(InterpreterReplFunctionStatements, LoopIterationsHaveFreshNestedScopes) {
    Session session;
    ASSERT_TRUE(session.submit(
        "int scoped(int n) { int total = 0; int x = 100;"
        " while (n > 0) { int x = n;"
        "  { int x = 2; total = total + x; }"
        "  total = total + x; n = n - 1; }"
        " return total + x; }"));
    auto result = session.submit("scoped(3)");
    ASSERT_TRUE(result) << result.error.message;
    EXPECT_EQ(signed_value(result->value), 112);
    ASSERT_TRUE(session.submit(
        "int escaped_loop() { int n = 1; while (n) { int hidden = 4; n = 0; } return hidden; }"));
    auto escaped = session.submit("escaped_loop()");
    EXPECT_FALSE(escaped);
    EXPECT_EQ(escaped.error.code, ErrorCode::missing_symbol);
    EXPECT_TRUE(session.variables().empty());
}

TEST(InterpreterReplFunctionStatements, BreakAndContinueTargetTheInnermostLoop) {
    Session session;
    ASSERT_TRUE(session.submit(
        "int controls(int n) { int total = 0;"
        " while (n > 0) { n = n - 1;"
        "  if (n == 2) continue;"
        "  int k = 3; while (k > 0) { k = k - 1;"
        "   { if (k == 1) continue; }"
        "   if (k == 0) break; total = total + 1; }"
        "  total = total + 10; if (n == 0) break; }"
        " return total; }"));
    auto result = session.submit("controls(4)");
    ASSERT_TRUE(result) << result.error.message;
    EXPECT_EQ(signed_value(result->value), 33);
    ASSERT_TRUE(session.submit(
        "int early(int n) { while (n) { if (n == 1) break; n = n - 1; } return n; }"));
    auto early = session.submit("early(3)");
    ASSERT_TRUE(early);
    EXPECT_EQ(signed_value(early->value), 1);
}

TEST(InterpreterReplFunctionStatements, InvalidLoopSyntaxPreservesDefinitions) {
    Session session;
    ASSERT_TRUE(session.submit("int f() { return 8; }"));
    EXPECT_FALSE(session.submit("int f() { continue; return 0; }"));
    EXPECT_FALSE(session.submit("int f() { if (1) break; return 0; }"));
    EXPECT_FALSE(session.submit("int f() { while () { break; } return 0; }"));
    EXPECT_FALSE(session.submit("int f() { while (1) { break } return 0; }"));
    EXPECT_FALSE(session.submit("int f() { while (1) return 0; }"));
    auto old = session.submit("f()");
    ASSERT_TRUE(old);
    EXPECT_EQ(signed_value(old->value), 8);
}

TEST(InterpreterReplFunctionStatements, EmptyInfiniteLoopsExhaustBudgetWithoutChangingSession) {
    Session session;
    ASSERT_TRUE(session.submit("int saved = 11;"));
    ASSERT_TRUE(session.submit("int spin() { while (1) {} return 0; }"));
    auto exhausted = session.submit("saved = spin();");
    EXPECT_FALSE(exhausted);
    EXPECT_EQ(exhausted.error.code, ErrorCode::limit);
    auto saved = session.submit("saved");
    ASSERT_TRUE(saved);
    EXPECT_EQ(signed_value(saved->value), 11);
    ASSERT_TRUE(session.submit("int once() { while (1) { break; } return saved; }"));
    auto once = session.submit("once()");
    ASSERT_TRUE(once);
    EXPECT_EQ(signed_value(once->value), 11);
}

TEST(InterpreterReplFunctionStatements, ContinueAndConditionCallsShareStatementBudget) {
    Session session;
    ASSERT_TRUE(session.submit("int yes() { return 1; }"));
    ASSERT_TRUE(session.submit("int spin() { while (yes()) { continue; } return 0; }"));
    auto exhausted = session.submit("spin()");
    EXPECT_FALSE(exhausted);
    EXPECT_EQ(exhausted.error.code, ErrorCode::limit);
    auto yes = session.submit("yes()");
    ASSERT_TRUE(yes);
    EXPECT_EQ(signed_value(yes->value), 1);
}

TEST(InterpreterReplFunctionStatements, LoopEvaluationFailureDoesNotLeakLocals) {
    Session session;
    ASSERT_TRUE(session.submit("int saved = 5;"));
    ASSERT_TRUE(session.submit(
        "int bad(int n) { while (n > 0) { int saved; return saved; } return 0; }"));
    auto bad = session.submit("bad(1)");
    EXPECT_FALSE(bad);
    EXPECT_EQ(bad.error.code, ErrorCode::uninitialized);
    auto saved = session.submit("saved");
    ASSERT_TRUE(saved);
    EXPECT_EQ(signed_value(saved->value), 5);
    auto skipped = session.submit("bad(0)");
    ASSERT_TRUE(skipped);
    EXPECT_EQ(signed_value(skipped->value), 0);
    EXPECT_EQ(session.variables().size(), 1u);
}

TEST(InterpreterReplFunctionStatements, ForLoopsAccumulateAcrossPersistentCalls) {
    Session session;
    ASSERT_TRUE(session.submit("int increment = 2;"));
    ASSERT_TRUE(session.submit(
        "int sum_for(int n) { int total = 0;"
        " for (int i = 0; i < n; i = i + 1) {"
        "  int term = i * increment; total = total + term; }"
        " return total; }"));
    auto sum = session.submit("sum_for(5)");
    ASSERT_TRUE(sum) << sum.error.message;
    EXPECT_EQ(signed_value(sum->value), 20);
    auto empty = session.submit("sum_for(0)");
    ASSERT_TRUE(empty);
    EXPECT_EQ(signed_value(empty->value), 0);
    ASSERT_TRUE(session.submit("increment = 3;"));
    auto updated = session.submit("sum_for(5)");
    ASSERT_TRUE(updated);
    EXPECT_EQ(signed_value(updated->value), 30);
    EXPECT_EQ(session.variables().count("i"), 0u);
    EXPECT_EQ(session.variables().count("term"), 0u);
}

TEST(InterpreterReplFunctionStatements, ForContinueExecutesStepAndBreakSkipsIt) {
    Session session;
    ASSERT_TRUE(session.submit(
        "int controls_for() { int total = 0; int steps = 0;"
        " for (int i = 0; i < 8; i = i + 1) {"
        "  steps = steps + 1;"
        "  if (i == 1) continue;"
        "  if (i == 4) break;"
        "  total = total + i; }"
        " return total * 10 + steps; }"));
    auto result = session.submit("controls_for()");
    ASSERT_TRUE(result) << result.error.message;
    EXPECT_EQ(signed_value(result->value), 55);
    ASSERT_TRUE(session.submit(
        "int skip_step() { int i = 0;"
        " for (; 1; i = 1 / 0) { break; } return i; }"));
    auto skipped = session.submit("skip_step()");
    ASSERT_TRUE(skipped);
    EXPECT_EQ(signed_value(skipped->value), 0);
}

TEST(InterpreterReplFunctionStatements, ForInitializerHasLoopScopeAndBodyHasFreshScope) {
    Session session;
    ASSERT_TRUE(session.submit("int i = 40;"));
    ASSERT_TRUE(session.submit(
        "int scopes_for() { int i = 10; int total = 0;"
        " for (int i = 0; i < 3; i = i + 1) {"
        "  int local = i; { int i = 2; local = local + i; }"
        "  total = total + local; }"
        " return total + i; }"));
    auto result = session.submit("scopes_for()");
    ASSERT_TRUE(result) << result.error.message;
    EXPECT_EQ(signed_value(result->value), 19);
    ASSERT_TRUE(session.submit(
        "int escaped_for() { for (int hidden = 0; hidden < 1; hidden = hidden + 1) {}"
        " return hidden; }"));
    auto escaped = session.submit("escaped_for()");
    EXPECT_FALSE(escaped);
    EXPECT_EQ(escaped.error.code, ErrorCode::missing_symbol);
    auto global = session.submit("i");
    ASSERT_TRUE(global);
    EXPECT_EQ(signed_value(global->value), 40);
}

TEST(InterpreterReplFunctionStatements, ForSupportsExistingSimpleStatementForms) {
    Session session;
    ASSERT_TRUE(session.submit("int identity(int n) { return n; }"));
    ASSERT_TRUE(session.submit(
        "int forms() { int i = 99; int total = 0;"
        " for (i = 0; i < 3; i = i + 1) { total = total + i; }"
        " for (identity(i); i < 5; identity(i)) { i = i + 1; }"
        " for (; i < 7;) { i = i + 1; }"
        " for (int j; 0;) { return j; }"
        " return total * 10 + i; }"));
    auto result = session.submit("forms()");
    ASSERT_TRUE(result) << result.error.message;
    EXPECT_EQ(signed_value(result->value), 37);
    ASSERT_TRUE(session.submit(
        "int uninitialized_for() { for (int n = n; 0;) {} return 0; }"));
    auto uninitialized = session.submit("uninitialized_for()");
    EXPECT_FALSE(uninitialized);
    EXPECT_EQ(uninitialized.error.code, ErrorCode::uninitialized);
}

TEST(InterpreterReplFunctionStatements, NestedForWhileAndDoPropagateControl) {
    Session session;
    ASSERT_TRUE(session.submit(
        "int nested_for(int n) { int total = 0;"
        " for (int i = 0; i < n; i = i + 1) {"
        "  int k = 0; while (k < 3) { k = k + 1;"
        "   if (k == 2) continue; if (i == 2) break; total = total + 1; }"
        "  if (i == 3) return total; } return total; }"));
    auto result = session.submit("nested_for(6)");
    ASSERT_TRUE(result) << result.error.message;
    EXPECT_EQ(signed_value(result->value), 6);
    ASSERT_TRUE(session.submit(
        "int do_control() { int i = 0; int total = 0;"
        " do { i = i + 1; if (i == 2) continue;"
        "  total = total + i; if (i == 4) break; } while (i < 10);"
        " return total; }"));
    auto do_result = session.submit("do_control()");
    ASSERT_TRUE(do_result) << do_result.error.message;
    EXPECT_EQ(signed_value(do_result->value), 8);
}

TEST(InterpreterReplFunctionStatements, EmptyForAndDoLoopsShareExecutionBudgets) {
    Session session;
    ASSERT_TRUE(session.submit("int saved = 12;"));
    ASSERT_TRUE(session.submit("int spin_for() { for (;;) {} return 0; }"));
    auto empty = session.submit("saved = spin_for();");
    EXPECT_FALSE(empty);
    EXPECT_EQ(empty.error.code, ErrorCode::limit);
    auto saved = session.submit("saved");
    ASSERT_TRUE(saved);
    EXPECT_EQ(signed_value(saved->value), 12);
    ASSERT_TRUE(session.submit("int yes_for() { return 1; }"));
    ASSERT_TRUE(session.submit("int call_for() { for (; yes_for();) {} return 0; }"));
    auto calls = session.submit("call_for()");
    EXPECT_FALSE(calls);
    EXPECT_EQ(calls.error.code, ErrorCode::limit);
    ASSERT_TRUE(session.submit("int spin_do() { do {} while (1); return 0; }"));
    auto do_loop = session.submit("spin_do()");
    EXPECT_FALSE(do_loop);
    EXPECT_EQ(do_loop.error.code, ErrorCode::limit);
    auto recovered = session.submit("yes_for()");
    ASSERT_TRUE(recovered);
    EXPECT_EQ(signed_value(recovered->value), 1);
}

TEST(InterpreterReplFunctionStatements, DoLoopTestsAfterBodyAndOnContinue) {
    Session session;
    ASSERT_TRUE(session.submit(
        "int do_once() { int n = 0; do { n = n + 1; } while (0); return n; }"));
    auto once = session.submit("do_once()");
    ASSERT_TRUE(once);
    EXPECT_EQ(signed_value(once->value), 1);
    ASSERT_TRUE(session.submit(
        "int do_continue() { int n = 0; do { n = n + 1; continue; } while (n < 3); return n; }"));
    auto continued = session.submit("do_continue()");
    ASSERT_TRUE(continued);
    EXPECT_EQ(signed_value(continued->value), 3);
    ASSERT_TRUE(session.submit("int do_return() { do { return 7; } while (1 / 0); return 0; }"));
    auto returned = session.submit("do_return()");
    ASSERT_TRUE(returned);
    EXPECT_EQ(signed_value(returned->value), 7);
}

TEST(InterpreterReplFunctionStatements, InvalidForAndDoSyntaxPreservesDefinitions) {
    Session session;
    ASSERT_TRUE(session.submit("int f() { return 9; }"));
    EXPECT_FALSE(session.submit("int f() { for (int i = 0; i < 2) {} return 0; }"));
    EXPECT_FALSE(session.submit("int f() { for (; ; int i = 0) {} return 0; }"));
    EXPECT_FALSE(session.submit("int f() { for (;;) return 0; }"));
    EXPECT_FALSE(session.submit("int f() { for (; ;) {} return 0; }"));
    EXPECT_FALSE(session.submit("int f() { do {} while (); return 0; }"));
    EXPECT_FALSE(session.submit("int f() { do {} while (1) return 0; }"));
    auto old = session.submit("f()");
    ASSERT_TRUE(old);
    EXPECT_EQ(signed_value(old->value), 9);
}

TEST(InterpreterReplStatements, CompoundAssignmentsAndIncrementStep) {
    Session session;
    ASSERT_TRUE(session.submit("int x = 2;"));
    ASSERT_TRUE(session.submit("x *= 1 + 2;"));
    ASSERT_TRUE(session.submit("++x;"));
    ASSERT_TRUE(session.submit("x--;"));
    ASSERT_TRUE(session.submit("x <<= 1;"));
    auto value=session.submit("x"); ASSERT_TRUE(value); EXPECT_EQ(signed_value(value->value),12);
    EXPECT_FALSE(session.submit("x /= 0;"));
    value=session.submit("x"); ASSERT_TRUE(value); EXPECT_EQ(signed_value(value->value),12);
    ASSERT_TRUE(session.submit("int sum(int n) { int total = 0; for (int i = 0; i < n; ++i) { total += i; } return total; }"));
    auto sum=session.submit("sum(5)"); ASSERT_TRUE(sum); EXPECT_EQ(signed_value(sum->value),10);
    ASSERT_TRUE(session.submit("bool flag = true;"));
    EXPECT_FALSE(session.submit("flag++;"));
    EXPECT_FALSE(session.submit("x++ + 1"));
}
} // namespace cxc::interpret

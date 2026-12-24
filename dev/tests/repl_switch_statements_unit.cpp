// SPDX-License-Identifier: Apache-2.0
#include "interpreter/repl.hpp"

#include <cassert>

namespace cxc::interpret {

void SelectsAndFallsThroughLabels() {
    Session session;
    assert(session.submit(
        "int select_value(int n) { int result = 0;"
        " switch (n) {"
        " case 1: result += 1;"
        " case 2: result += 10; break;"
        " case 3: result += 100;"
        " default: result += 1000;"
        " } return result; }"));
    auto one = session.submit("select_value(1)");
    assert(one);
    assert((signed_value(one->value)) == (11));
    auto two = session.submit("select_value(2)");
    assert(two);
    assert((signed_value(two->value)) == (10));
    auto three = session.submit("select_value(3)");
    assert(three);
    assert((signed_value(three->value)) == (1100));
    auto other = session.submit("select_value(9)");
    assert(other);
    assert((signed_value(other->value)) == (1000));
}

void DefaultCanPrecedeCasesAndFallThrough() {
    Session session;
    assert(session.submit(
        "int first_default(int n) { int x = 0; switch (n) {"
        " default: x += 1; case 2: x += 10; break; case 3: x += 100;"
        " } return x; }"));
    auto fallback = session.submit("first_default(0)");
    assert(fallback);
    assert((signed_value(fallback->value)) == (11));
    auto matched = session.submit("first_default(2)");
    assert(matched);
    assert((signed_value(matched->value)) == (10));
    auto last = session.submit("first_default(3)");
    assert(last);
    assert((signed_value(last->value)) == (100));
}

void ConstantExpressionsAndNoMatchingLabel() {
    Session session;
    assert(session.submit(
        "int constants(int n) { switch (n) {"
        " case -2: return 7; case (1 << 2) + 1: return 9;"
        " } return 0; }"));
    auto negative = session.submit("constants(-2)");
    assert(negative);
    assert((signed_value(negative->value)) == (7));
    auto expression = session.submit("constants(5)");
    assert(expression);
    assert((signed_value(expression->value)) == (9));
    auto missing = session.submit("constants(1)");
    assert(missing);
    assert((signed_value(missing->value)) == (0));
}

void BreakAndContinueTargetCorrectConstructs() {
    Session session;
    assert(session.submit(
        "int nested(int n) { int total = 0;"
        " for (int i = 0; i < n; ++i) {"
        "  switch (i) {"
        "   case 0: continue;"
        "   case 1: { int k = 0; while (k < 3) { ++k;"
        "     if (k == 2) break; total += 1; } } break;"
        "   case 2: switch (i) { case 2: total += 10; break; default: total += 100; }"
        "     total += 20; break;"
        "   default: total += 1000;"
        "  } total += 100;"
        " } return total; }"));
    auto result = session.submit("nested(4)");
    assert(result);
    assert((signed_value(result->value)) == (1331));
}

void ReturnPropagatesThroughSwitchAndLoops() {
    Session session;
    assert(session.submit(
        "int find_value(int n) { do { switch (n) {"
        " case 2: return 42; default: break; } --n;"
        " } while (n > 0); return 0; }"));
    auto found = session.submit("find_value(4)");
    assert(found);
    assert((signed_value(found->value)) == (42));
    auto missing = session.submit("find_value(1)");
    assert(missing);
    assert((signed_value(missing->value)) == (0));
}

void EvaluatesConditionOnceAndDoesNotEvaluateOtherBranches() {
    Session session;
    assert(session.submit("int select(int n) { return n + 1; }"));
    assert(session.submit(
        "int once(int n) { switch (select(n)) {"
        " case 1: return 10; case 2: return 20; default: return unknown(); } }"));
    auto result = session.submit("once(1)");
    assert(result);
    assert((signed_value(result->value)) == (20));
    auto failure = session.submit("once(9)");
    assert(!failure);
}

void RejectsInvalidLabelsWithoutReplacingDefinition() {
    Session session;
    assert(session.submit("int f(int n) { return n + 1; }"));
    assert(!session.submit("int f(int n) { switch (n) { case 2: break; case 1 + 1: break; } return 0; }"));
    assert(!session.submit("int f(int n) { switch (n) { default: break; default: break; } return 0; }"));
    assert(!session.submit("int f(int n) { case 1: return 0; }"));
    assert(!session.submit("int f(int n) { default: return 0; }"));
    assert(!session.submit("int f(int n) { switch (n) { case n: return 0; } return 1; }"));
    assert(!session.submit("int f(int n) { switch (n) { case f(1): return 0; } return 1; }"));
    assert(!session.submit("int f(int n) { switch (n) { case 1.5: return 0; } return 1; }"));
    assert(!session.submit("int f(int n) { switch (n) { case 1: int x = 2; case 2: return x; } return 0; }"));
    assert(!session.submit("int f(int n) { switch (n) { case 1: continue; } return 0; }"));
    auto previous = session.submit("f(5)");
    assert(previous);
    assert((signed_value(previous->value)) == (6));
}

void BracedLocalsAndNestedLabelsRemainInBodyTree() {
    Session session;
    assert(session.submit(
        "int scoped(int n) { switch (n) { case 1: { int x = 4;"
        " switch (x) { case 4: return x; default: break; } } break;"
        " default: break; } return 0; }"));
    const auto& body = session.functions().at("scoped").body;
    assert(!body.empty());
    assert((body.front().kind) == (ReplStatement::Kind::switch_statement));
    assert((body.front().body.size()) >= (2u));
    assert((body.front().body[0].kind) == (ReplStatement::Kind::case_label));
    assert((body.front().body[1].kind) == (ReplStatement::Kind::block));
    auto result = session.submit("scoped(1)");
    assert(result);
    assert((signed_value(result->value)) == (4));
}

void RejectsFloatingConditionAndPreservesBudgets() {
    Session session;
    assert(session.submit("int floating(double n) { switch (n) { default: return 1; } }"));
    auto invalid = session.submit("floating(1.5)");
    assert(!invalid);
    assert((invalid.error.code) == (ErrorCode::type));
    assert(session.submit("int spin_switch() { while (1) { switch (1) { case 1: continue; } } return 0; }"));
    auto exhausted = session.submit("spin_switch()");
    assert(!exhausted);
    assert((exhausted.error.code) == (ErrorCode::limit));
    assert(session.submit("int after_switch() { switch (0) { default: return 7; } }"));
    auto after = session.submit("after_switch()");
    assert(after);
    assert((signed_value(after->value)) == (7));
}

} // namespace cxc::interpret

int main() {
    cxc::interpret::SelectsAndFallsThroughLabels();
    cxc::interpret::DefaultCanPrecedeCasesAndFallThrough();
    cxc::interpret::ConstantExpressionsAndNoMatchingLabel();
    cxc::interpret::BreakAndContinueTargetCorrectConstructs();
    cxc::interpret::ReturnPropagatesThroughSwitchAndLoops();
    cxc::interpret::EvaluatesConditionOnceAndDoesNotEvaluateOtherBranches();
    cxc::interpret::RejectsInvalidLabelsWithoutReplacingDefinition();
    cxc::interpret::BracedLocalsAndNestedLabelsRemainInBodyTree();
    cxc::interpret::RejectsFloatingConditionAndPreservesBudgets();
    return 0;
}

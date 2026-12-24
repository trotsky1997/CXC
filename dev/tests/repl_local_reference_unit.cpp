// SPDX-License-Identifier: Apache-2.0
#include "interpreter/repl.hpp"

#include <cassert>
#include <iostream>

namespace cxc::interpret {
namespace {
void expect_value(Session& session, const char* source, std::int64_t expected) {
    auto result = session.submit(source);
    assert(result);
    assert(result->has_value);
    const auto actual=signed_value(result->value);
    if(actual!=expected) std::cerr<<source<<": expected "<<expected<<", got "<<actual<<'\n';
    assert(actual==expected);
}

void MutableAliasesShareOwners() {
    Session session;
    assert(session.submit(
        "int alias_mutation(int n) {"
        " int x = n; int& a = x; auto& b = a;"
        " a += 3; ++b; x *= 2; b--;"
        " return x * 100 + a * 10 + b; }"));
    expect_value(session, "alias_mutation(2)", 1221);
    expect_value(session, "alias_mutation(0)", 777);
}

void ShadowingKeepsOriginalIdentity() {
    Session session;
    assert(session.submit(
        "int shadow_alias() { int x = 3; int& outer = x;"
        " { int x = 20; int& inner = x;"
        "   outer += 4; inner += 2;"
        "   { int x = 100; auto& deepest = inner; ++deepest; ++x; }"
        "   if (x != 23) return -1; }"
        " return x * 10 + outer; }"));
    expect_value(session, "shadow_alias()", 77);
}

void ConstAliasesAndParameters() {
    Session session;
    assert(session.submit(
        "int const_alias(int n) { int& p = n; const int& view = p;"
        " int const& second = view; const auto& inferred = second;"
        " const int fixed = 2; int const suffix = 3; auto v = fixed + suffix;"
        " p += v; return n * 100 + view * 10 + inferred; }"));
    expect_value(session, "const_alias(4)", 999);
    expect_value(session, "const_alias(1)", 666);
}

void ForAndSwitchScopes() {
    Session session;
    assert(session.submit(
        "int loop_alias(int n) { int total = 0; int& sum = total;"
        " for (int i = 0; i < n; ++i) {"
        "   auto& index = i; int fresh = 1; int& local = fresh;"
        "   switch (index) {"
        "     case 0: { const int& v = local; sum += v; } break;"
        "     default: { int& v = sum; v += index; ++local; v += local; } break;"
        "   }"
        " } return total; }"));
    expect_value(session, "loop_alias(3)", 8);
    expect_value(session, "loop_alias(1)", 1);
    expect_value(session, "loop_alias(0)", 0);
    assert(session.submit(
        "int for_reference() { int n = 0;"
        " for (int& r = n; r < 4; ++r) { const auto& v = r; n += v; }"
        " return n; }"));
    expect_value(session, "for_reference()", 7);
}

void UninitializedOwnersAndReferences() {
    Session session;
    assert(session.submit(
        "int initialize_local() { int x; int& r = x; r = 12; return x; }"));
    expect_value(session, "initialize_local()", 12);
    assert(session.submit("int read_uninitialized() { int x; const int& r = x; return r; }"));
    auto bad = session.submit("read_uninitialized()");
    assert(!bad);
    assert(bad.error.code == ErrorCode::uninitialized);
    assert(session.submit("int update_uninitialized() { int x; int& r = x; ++r; return x; }"));
    auto update = session.submit("update_uninitialized()");
    assert(!update);
    assert(update.error.code == ErrorCode::uninitialized);
    assert(session.submit("int self_init() { int x = 4; { auto x = x; } return x; }"));
    assert(!session.submit("self_init()"));
}

void RejectsReadonlyAndInvalidBindings() {
    Session session;
    assert(session.submit("int global_value = 8;"));
    assert(session.submit("int readonly_assign() { const int x = 1; x = 2; return x; }"));
    assert(!session.submit("readonly_assign()"));
    assert(session.submit("int readonly_alias() { int x = 1; const int& r = x; r += 2; return x; }"));
    assert(!session.submit("readonly_alias()"));
    assert(session.submit("int readonly_increment() { int x = 1; const auto& r = x; ++r; return x; }"));
    assert(!session.submit("readonly_increment()"));
    assert(session.submit("int mutable_const() { const int x = 1; int& r = x; return r; }"));
    assert(!session.submit("mutable_const()"));
    assert(session.submit("int mutable_const_alias() { int x = 1; const int& a = x; auto& b = a; return b; }"));
    assert(!session.submit("mutable_const_alias()"));
    assert(session.submit("int wrong_type() { int x = 1; const double& r = x; return r; }"));
    expect_value(session, "wrong_type()", 1);
    assert(session.submit("int temporary() { const int& r = 1; return r; }"));
    expect_value(session, "temporary()", 1);
    assert(!session.submit("int temporary_expr() { int x = 1; auto& r = x + 1; return r; }"));
    assert(session.submit("int temporary_call() { const int& r = temporary(); return r; }"));
    expect_value(session, "temporary_call()", 1);
    assert(session.submit("int global_ref() { const int& r = global_value; return r; }"));
    assert(!session.submit("global_ref()"));
    assert(!session.submit("int missing_auto() { auto x; return 0; }"));
    assert(!session.submit("int missing_const() { const int x; return 0; }"));
    assert(!session.submit("int missing_ref() { int& x; return 0; }"));
    assert(session.submit("int constant_local() { constexpr int x = 1; const int& r = x; return r; }"));
    expect_value(session, "constant_local()", 1);
    assert(session.submit("int mutable_constant() { constexpr int x{1}; int& r = x; return r; }"));
    assert(!session.submit("mutable_constant()"));
    assert(!session.submit("int& ref_return() { int x = 1; return x; }"));
    assert(!session.submit("int ref_param(int& x) { return x; }"));
    expect_value(session, "global_value", 8);
}

void LexicalLifetimeAndCallIsolation() {
    Session session;
    assert(session.submit(
        "int scope_end() { { int x = 2; int& r = x; ++r; } return r; }"));
    assert(!session.submit("scope_end()"));
    assert(session.submit(
        "int isolated(int n) { int x = n; int& r = x;"
        " for (int i = 0; i < 3; ++i) { int y = i; int& a = y; ++a; r += a; }"
        " return x; }"));
    expect_value(session, "isolated(10)", 16);
    expect_value(session, "isolated(10)", 16);
    expect_value(session, "isolated(0)", 6);
    assert(session.submit(
        "int recurse_alias(int n) { int& r = n; if (r <= 0) return 0;"
        " int child = recurse_alias(n - 1); ++r; return child + r; }"));
    expect_value(session, "recurse_alias(3)", 9);
    expect_value(session, "recurse_alias(3)", 9);
}

void InferredScalarTypesAndParentheses() {
    Session session;
    assert(session.submit(
        "double inferred_types() { double x = 2.5; const auto v = x;"
        " auto& r = ((x)); r += 1.5; return v + x; }"));
    auto result = session.submit("inferred_types()");
    assert(result);
    assert(result->value.kind == K::F64);
    assert(session.submit("int exact_type() { double x = 1.5; int& r = x; return 0; }"));
    assert(!session.submit("exact_type()"));
}
} // namespace
} // namespace cxc::interpret

int main() {
    cxc::interpret::MutableAliasesShareOwners();
    cxc::interpret::ShadowingKeepsOriginalIdentity();
    cxc::interpret::ConstAliasesAndParameters();
    cxc::interpret::ForAndSwitchScopes();
    cxc::interpret::UninitializedOwnersAndReferences();
    cxc::interpret::RejectsReadonlyAndInvalidBindings();
    cxc::interpret::LexicalLifetimeAndCallIsolation();
    cxc::interpret::InferredScalarTypesAndParentheses();
}

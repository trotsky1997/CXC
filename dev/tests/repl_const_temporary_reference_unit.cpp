// SPDX-License-Identifier: Apache-2.0
#include "interpreter/repl.hpp"

#include <cassert>
#include <cstdint>
#include <iostream>

using namespace cxc::interpret;

namespace {

void expect_value(Session& session, const char* source, std::int64_t expected) {
    auto result = session.submit(source);
    if (!result) std::cerr << source << ": " << result.error.message << '\n';
    assert(result && result->has_value && !result->text);
    const auto actual = signed_value(result->value);
    if (actual != expected) std::cerr << source << ": expected " << expected << ", got " << actual << '\n';
    assert(actual == expected);
}

void literal_and_arithmetic() {
    Session session;
    assert(session.submit(
        "int literal() { const int& r = 1; return r; }"));
    expect_value(session, "literal()", 1);
    assert(session.submit(
        "int arithmetic(int n) { const int& r = n * 3 + 2;"
        " n = 100; const auto& s = (r + 4); return r * 10 + s; }"));
    expect_value(session, "arithmetic(2)", 92);
    expect_value(session, "arithmetic(0)", 26);
    assert(session.submit(
        "int inferred() { const auto& r = 7; const auto& s = 2 + 3;"
        " return r * 10 + s; }"));
    expect_value(session, "inferred()", 75);
}

void call_and_conversion() {
    Session session;
    assert(session.submit("int scalar_result(int n) { return n + 2; }"));
    assert(session.submit(
        "int from_call(int n) { const int& r = scalar_result(n);"
        " const auto& s = scalar_result(r); return r * 10 + s; }"));
    expect_value(session, "from_call(3)", 57);
    expect_value(session, "from_call(8)", 112);
    assert(session.submit(
        "int converted() { const double& r = 3; const double& s = 2 + 2;"
        " return (r == 3.0) && (s == 4.0); }"));
    expect_value(session, "converted()", 1);
    assert(session.submit(
        "int converted_call() { const double& r = scalar_result(4);"
        " return r == 6.0; }"));
    expect_value(session, "converted_call()", 1);
}

void aliases_and_snapshots() {
    Session session;
    assert(session.submit(
        "int aliases() { int x = 4; const int& alias = x;"
        " const auto& chain = alias; const int& snapshot = x + 1;"
        " const int& literal = 3; ++x; return alias * 1000 + chain * 100 + snapshot * 10 + literal; }"));
    expect_value(session, "aliases()", 5553);
    assert(session.submit(
        "int mutable_alias() { int x = 2; int& writable = x;"
        " const int& view = writable; const auto& temporary = writable * 2;"
        " writable = 9; return view * 10 + temporary; }"));
    expect_value(session, "mutable_alias()", 94);
}

void scope_and_invocations() {
    Session session;
    assert(session.submit(
        "int scopes(int n) { const int& outer = n + 1; int sum = 0;"
        " { const int& inner = outer + 2; sum += inner; }"
        " for (int i = 0; i < 3; ++i) { const auto& item = i + outer; sum += item; }"
        " return sum + outer; }"));
    expect_value(session, "scopes(2)", 20);
    expect_value(session, "scopes(0)", 10);
    expect_value(session, "scopes(2)", 20);
    assert(session.submit(
        "int recursive(int n) { const int& r = n + 1;"
        " if (n == 0) return r; int child = recursive(n - 1); return r + child; }"));
    expect_value(session, "recursive(3)", 10);
    expect_value(session, "recursive(1)", 3);
    assert(!session.variables().contains("outer"));
    assert(!session.variables().contains("inner"));
    assert(!session.variables().contains("item"));
    assert(!session.submit("int escaped() { { const int& local = 4; } return local; }") ||
           !session.submit("escaped()"));
}

void reject_invalid_bindings_and_writes() {
    Session session;
    assert(session.submit("int scalar() { return 5; }"));
    // Function bodies may be checked when invoked, so accept either rejection point.
    auto reject_function = [&](const char* declaration, const char* invocation) {
        auto declared = session.submit(declaration);
        if (declared) assert(!session.submit(invocation));
    };
    reject_function("int bad_literal() { int& r = 1; return r; }", "bad_literal()");
    reject_function("int bad_expression() { int x = 2; auto& r = x + 1; return r; }", "bad_expression()");
    reject_function("int bad_call() { int& r = scalar(); return r; }", "bad_call()");
    reject_function("int bad_conversion() { double& r = 3; return 0; }", "bad_conversion()");
    reject_function("int bad_assign() { const int& r = 1; r = 2; return r; }", "bad_assign()");
    reject_function("int bad_update() { const auto& r = 1 + 2; r += 1; return r; }", "bad_update()");
    reject_function("int bad_increment() { const int& r = scalar(); ++r; return r; }", "bad_increment()");
    reject_function("int bad_chain() { const int& r = 4; int& alias = r; return alias; }", "bad_chain()");
    reject_function("int bad_missing() { const int& r; return 0; }", "bad_missing()");
    expect_value(session, "scalar()", 5);
}

} // namespace

int main() {
    literal_and_arithmetic();
    call_and_conversion();
    aliases_and_snapshots();
    scope_and_invocations();
    reject_invalid_bindings_and_writes();
    return 0;
}

// SPDX-License-Identifier: Apache-2.0
#include "interpreter/repl.hpp"
#include "interpreter/repl_type_display.hpp"

#include <cassert>
#include <cstdio>
#include <cmath>

using namespace cxc::interpret;

int main() {
    Session session;
    auto ok=[&](const char* source) {
        auto result=session.submit(source);
        if (!result) std::fprintf(stderr, "%s: %s\n", source, result.error.message.c_str());
        assert(result);
    };
    auto type_error=[&](const char* source) {
        auto result=session.submit(source);
        if (result || result.error.code!=ErrorCode::type)
            std::fprintf(stderr,"%s: expected type error, got %s (code %d)\n",source,
                         result?"success":result.error.message.c_str(),
                         result?-1:static_cast<int>(result.error.code));
        assert(!result && result.error.code==ErrorCode::type);
    };
    auto integer=[&](const char* source) {
        auto result=session.submit(source);
        assert(result && result->has_value && !result->text);
        return signed_value(result->value);
    };

    ok("const int first = 4;");
    ok("int const second = first + 2;");
    ok("const auto inferred = second * 2;");
    assert(integer("inferred") == 12);
    assert(session.variables().at("first").read_only);
    assert(!session.variables().at("first").constant_expression);
    assert(session.variables().at("second").read_only);
    assert(session.variables().at("inferred").read_only);

    type_error("const int missing;");
    type_error("int const missing;");
    type_error("const auto missing;");
    type_error("constexpr int missing;");
    type_error("constexpr auto missing;");
    assert(!session.variables().count("missing"));
    type_error("first = 99;");
    type_error("first += 2;");
    type_error("first *= 2;");
    type_error("++first;");
    type_error("first++;");
    type_error("--first;");
    type_error("first--;");
    assert(integer("first") == 4);
    type_error("int first = 100;");
    type_error("const int first = 100;");
    assert(integer("first") == 4);

    ok("int mutable_value = 3;");
    ok("const int runtime = mutable_value + 1;");
    ok("mutable_value = 10;");
    assert(integer("runtime") == 4);
    assert(!session.variables().at("runtime").constant_expression);
    type_error("constexpr int bad = mutable_value;");
    type_error("constexpr auto bad = runtime;");
    assert(!session.variables().count("bad"));

    ok("constexpr int base = (2 + 3) * 4;");
    ok("constexpr auto next = base + 1;");
    ok("constexpr bool valid = next == 21 && base > 0;");
    ok("constexpr double ratio = 3.0 / 2.0;");
    ok("constexpr auto scaled = ratio * 2.0;");
    assert(integer("next") == 21);
    assert(session.variables().at("base").read_only);
    assert(session.variables().at("base").constant_expression);
    assert(format_repl_binding_type(session.variables().at("base"))=="constexpr i32");
    assert(format_repl_binding_type(session.variables().at("first"))=="const i32");
    assert(session.variables().at("valid").type==K::I1);
    assert(std::fabs(float_value(session.variables().at("scaled").value)-3.0)<1e-9);
    type_error("next = 0;");
    type_error("next += 2;");
    type_error("++next;");
    type_error("next--;");
    type_error("constexpr int next = 99;");
    assert(integer("next") == 21);
    type_error("constexpr auto bad = \"text\";");
    type_error("constexpr int bad = \"text\";");
    assert(!session.variables().count("bad"));

    ok("int plus_one(int x) { return x + 1; }");
    assert(integer("plus_one(4)") == 5);
    type_error("constexpr auto bad = plus_one(4);");
    type_error("constexpr bool bad = false && mutable_value;");
    assert(!session.variables().count("bad"));
    ok("auto ordinary = plus_one(2);");
    assert(integer("ordinary") == 3);
    assert(!session.variables().at("ordinary").read_only);

    ok("static_assert(valid);");
    ok("static_assert((base + 1) == next, \"matching values\");");
    ok("static_assert((ratio > 1.0) && (scaled == 3.0));");
    type_error("static_assert(false, \"expected failure\");");
    type_error("static_assert(mutable_value == 10);");
    type_error("static_assert(plus_one(2) == 3);");
    type_error("static_assert(\"text\");");
    auto malformed=session.submit("static_assert(true, 42);");
    assert(!malformed && malformed.error.code==ErrorCode::syntax);
    malformed=session.submit("static_assert(true)");
    assert(!malformed && malformed.error.code==ErrorCode::syntax);
    assert(integer("base") == 20);
    assert(integer("mutable_value") == 10);

    // Function-body assertions are checked when the function is declared.
    ok("int assert_locals(int x) { static_assert((2 + 3) * 4 == 20); "
       "{ static_assert(7 / 2 == 3, \"integer division\"); } return x + 1; }");
    assert(integer("assert_locals(4)") == 5);
    assert(integer("assert_locals(0)") == 1);
    ok("int assert_nested() { { { static_assert(true, \"nested\"); } } return 7; }");
    assert(integer("assert_nested()") == 7);
    ok("int assert_local_constants(int x) { constexpr int base = 5; constexpr int next = base * 2; "
       "static_assert(next == 10); return x + next; }");
    assert(integer("assert_local_constants(1)") == 11);
    ok("int assert_local_shadowing() { constexpr int value = 4; "
       "{ constexpr int value = 9; static_assert(value == 9); } "
       "static_assert(value == 4); return value; }");
    assert(integer("assert_local_shadowing()") == 4);
    type_error("int assert_runtime_local(int x) { int value = x; static_assert(value == 1); return value; }");

    type_error("int assert_false() { static_assert(false); return 1; }");
    type_error("int assert_false_message() { static_assert(2 * 3 == 7, \"failed\"); return 1; }");
    type_error("int assert_nested_false() { { static_assert(1 == 0); } return 1; }");
    assert(!session.functions().count("assert_false"));
    assert(!session.functions().count("assert_false_message"));
    assert(!session.functions().count("assert_nested_false"));

    ok("int assert_replace(int x) { return x + 2; }");
    type_error("int assert_replace(int x) { static_assert(false); return x + 9; }");
    assert(integer("assert_replace(3)") == 5);
    ok("int assert_replace(int x) { static_assert(4 > 2); return x + 3; }");
    assert(integer("assert_replace(3)") == 6);

    type_error("int assert_parameter(int x) { static_assert(x == 1); return x; }");
    type_error("int assert_parameter_branch(int x) { static_assert(true || x); return x; }");
    type_error("int assert_call() { static_assert(plus_one(1) == 2); return 1; }");
    type_error("int assert_call_branch() { static_assert(true || plus_one(1)); return 1; }");
    assert(!session.functions().count("assert_parameter"));
    assert(!session.functions().count("assert_parameter_branch"));
    assert(!session.functions().count("assert_call"));
    assert(!session.functions().count("assert_call_branch"));

    auto syntax_error=[&](const char* source) {
        auto result=session.submit(source);
        assert(!result && result.error.code==ErrorCode::syntax);
    };
    syntax_error("int assert_empty() { static_assert(); return 1; }");
    syntax_error("int assert_message() { static_assert(true, 42); return 1; }");
    syntax_error("int assert_missing_semicolon() { static_assert(true) return 1; }");
    assert(!session.functions().count("assert_empty"));
    assert(!session.functions().count("assert_message"));
    assert(!session.functions().count("assert_missing_semicolon"));
    auto malformed_condition=session.submit("int assert_malformed() { static_assert(1 + ); return 1; }");
    assert(!malformed_condition);
    assert(!session.functions().count("assert_malformed"));
    ok("int assert_false() { static_assert(1); return 8; }");
    assert(integer("assert_false()") == 8);

    ok("string greeting = \"hello\";");
    auto text=session.submit("greeting + \"!\"");
    assert(text && text->text && text->text->bytes()=="hello!");
    ok("using Count = int;");
    ok("constexpr Count count = 7;");
    ok("Count const other = count;");
    assert(integer("other") == 7);
    assert(!session.variables().at("other").constant_expression);

    // Typed scalar list initialization of persistent bindings.
    ok("int list_zero{};");
    ok("int list_three{3};");
    ok("int list_equal = {3};");
    ok("int list_expression{list_three + list_equal * 2};");
    assert(integer("list_zero") == 0);
    assert(integer("list_three") == 3);
    assert(integer("list_equal") == 3);
    assert(integer("list_expression") == 9);
    assert(session.variables().at("list_zero").type==K::I32);
    assert(!session.variables().at("list_three").read_only);
    ok("list_three = 8;");
    assert(integer("list_three") == 8);
    assert(integer("list_expression") == 9);

    ok("const int list_const{};");
    ok("int const list_const_value{list_three + 1};");
    ok("const int list_const_equal = {3};");
    assert(integer("list_const") == 0);
    assert(integer("list_const_value") == 9);
    assert(integer("list_const_equal") == 3);
    assert(session.variables().at("list_const").read_only);
    assert(session.variables().at("list_const_value").read_only);
    assert(!session.variables().at("list_const_value").constant_expression);
    type_error("list_const_value = 1;");
    assert(integer("list_const_value") == 9);

    ok("constexpr int list_ce_zero{};");
    ok("constexpr int list_ce{base + 3};");
    ok("constexpr int list_ce_equal = {list_ce + 1};");
    assert(integer("list_ce_zero") == 0);
    assert(integer("list_ce") == 23);
    assert(integer("list_ce_equal") == 24);
    assert(session.variables().at("list_ce").read_only);
    assert(session.variables().at("list_ce").constant_expression);
    ok("static_assert(list_ce_equal == 24);");
    type_error("list_ce = 2;");
    type_error("constexpr int list_bad_ce{mutable_value};");
    assert(!session.variables().count("list_bad_ce"));

    ok("Count list_alias{};");
    ok("Count list_alias_value{count + 2};");
    ok("const Count list_alias_const = {count};");
    ok("constexpr Count list_alias_ce{count + 1};");
    assert(integer("list_alias") == 0);
    assert(integer("list_alias_value") == 9);
    assert(integer("list_alias_const") == 7);
    assert(integer("list_alias_ce") == 8);
    assert(session.variables().at("list_alias_const").read_only);
    assert(session.variables().at("list_alias_ce").constant_expression);
    ok("using Flag = bool;");
    ok("Flag list_flag{};");
    ok("Flag list_true{true};");
    assert(integer("list_flag") == 0);
    assert(integer("list_true") == 1);

    // List initialization rejects narrowing, including integral overflow.
    type_error("int list_bad_float{3.5};");
    type_error("int list_bad_equal = {3.0};");
    type_error("const int list_bad_const{2.5};");
    type_error("constexpr int list_bad_ce_float{1.0};");
    type_error("Count list_bad_alias{3.5};");
    type_error("int list_bad_range{2147483648};");
    type_error("Count list_bad_alias_range = {2147483648};");
    assert(!session.variables().count("list_bad_float"));
    assert(!session.variables().count("list_bad_equal"));
    assert(!session.variables().count("list_bad_const"));
    assert(!session.variables().count("list_bad_ce_float"));
    assert(!session.variables().count("list_bad_alias"));
    assert(!session.variables().count("list_bad_range"));
    assert(!session.variables().count("list_bad_alias_range"));
    // Failed declarations leave the name available for a later submission.
    ok("int list_bad_float{4};");
    assert(integer("list_bad_float") == 4);
    type_error("int list_three{1.5};");
    assert(integer("list_three") == 8);

    // Ordinary initialization and assignment retain scalar conversions.
    ok("int ordinary_conversion = 3.75;");
    assert(integer("ordinary_conversion") == 3);
    ok("ordinary_conversion = 6.75;");
    assert(integer("ordinary_conversion") == 6);
    ok("Count ordinary_alias = 2.5;");
    assert(integer("ordinary_alias") == 2);

    // Function-local lists use the same initialization and scope rules.
    ok("int list_locals(int x) { int a{}; int b{3}; int c = {x + b}; "
       "const int d{c + 1}; constexpr int e{2 + 3}; Count f{e}; "
       "a = d; return a + f; }");
    assert(integer("list_locals(4)") == 13);
    assert(integer("list_locals(0)") == 9);
    assert(!session.variables().count("a"));
    assert(!session.variables().count("d"));
    ok("int list_scope(int x) { int a{x}; { int a{7}; a += 1; } return a; }");
    assert(integer("list_scope(4)") == 4);
    ok("int list_local_const() { const int a{}; const Count b{3}; return a + b; }");
    assert(integer("list_local_const()") == 3);
    type_error("int bad_local_ce(int n) { constexpr int k{n}; return k; }");
    ok("int list_local_ce_zero() { constexpr int k{}; return k; }");
    assert(integer("list_local_ce_zero()") == 0);
    ok("int list_local_convert() { int a = 3.75; a = 6.75; return a; }");
    assert(integer("list_local_convert()") == 6);
    ok("int list_local_float() { int a{3.5}; return a; }");
    type_error("list_local_float()");
    ok("int list_local_range() { Count a = {2147483648}; return a; }");
    type_error("list_local_range()");
    ok("int list_local_readonly() { const int a{3}; a = 4; return a; }");
    type_error("list_local_readonly()");
    assert(integer("list_locals(4)") == 13);
    assert(integer("list_three") == 8);

    session.reset();
    assert(session.variables().empty());
    assert(session.functions().empty());
    assert(session.texts().empty());
    assert(session.types().empty());
    ok("constexpr int base = 1;");
    assert(integer("base") == 1);
    return 0;
}

// SPDX-License-Identifier: Apache-2.0
#include "interpreter/repl.hpp"
#include "interpreter/repl_type_display.hpp"

#include <cassert>
#include <cmath>

using namespace cxc::interpret;

int main() {
    Session session;
    auto ok=[&](const char* source) {
        auto result=session.submit(source);
        assert(result);
    };
    auto rejected=[&](const char* source) {
        auto result=session.submit(source);
        assert(!result);
    };
    auto integer=[&](const char* source) {
        auto result=session.submit(source);
        assert(result && result->has_value && !result->text);
        return signed_value(result->value);
    };
    auto stored=[&](const char* name) {
        return signed_value(session.variables().at(name).value);
    };

    ok("using Count = int;");
    ok("Count owner = 4;");
    ok("Count &first = owner;");
    ok("auto& second = first;");
    ok("const Count& view = second;");
    ok("auto const& view_chain = view;");
    assert(session.variables().at("first").reference_target == "owner");
    assert(session.variables().at("second").reference_target == "owner");
    assert(session.variables().at("view_chain").reference_target == "owner");
    assert(!session.variables().at("owner").reference_target);
    assert(!session.variables().at("second").read_only);
    assert(session.variables().at("view").read_only);
    assert(format_repl_binding_type(session.variables().at("owner")) == "i32");
    assert(format_repl_binding_type(session.variables().at("second")) == "i32&");
    assert(format_repl_binding_type(session.variables().at("view")) == "const i32&");

    ok("owner = 10;");
    assert(integer("first + second + view + view_chain") == 40);
    assert(stored("view_chain") == 10);
    ok("first += 3;");
    assert(stored("owner") == 13 && stored("second") == 13);
    ok("++second;");
    assert(integer("owner") == 14 && stored("view") == 14);
    ok("first--;");
    ok("--owner;");
    ok("second *= 2;");
    assert(integer("view_chain") == 24 && stored("first") == 24);
    ok("int read_shared() { return owner + first + second + view; }");
    assert(integer("read_shared()") == 96);
    rejected("view_chain = 100;");
    rejected("++view;");
    rejected("int& bad_readonly = view;");
    rejected("double& mismatch = owner;");
    rejected("const long& converted = owner;");
    rejected("int& temporary = 12;");
    rejected("const int& temporary = owner + 1;");
    rejected("int& self = self;");
    rejected("int& unknown_ref = missing;");
    rejected("int& first = owner;");
    rejected("constexpr int& constant_ref = owner;");
    rejected("int&& rvalue = owner;");
    rejected("int& no_initializer;");
    rejected("first /= 0;");
    assert(integer("owner") == 24 && stored("second") == 24);
    for(const char* name:{"bad_readonly","mismatch","converted","temporary","self","unknown_ref","constant_ref","rvalue","no_initializer"})
        assert(!session.variables().count(name));

    ok("const int immutable = 9;");
    ok("auto const& read = immutable;");
    rejected("auto& mutable_alias = immutable;");
    assert(integer("read") == 9);
    ok("string text = \"hello\";");
    rejected("auto& text_alias = text;");
    rejected("auto& fn_alias = read_shared;");
    session.reset();
    assert(session.variables().empty() && session.functions().empty());
    rejected("owner");
    ok("int owner = 1;");
    assert(stored("owner")==1);
    return 0;
}

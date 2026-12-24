// SPDX-License-Identifier: Apache-2.0
#include "repl.hpp"
#include <cassert>

using namespace cxc::interpret;
namespace {

void ExplicitAndOmittedArguments() {
    Session session;
    auto declaration = session.submit("int sum(int a, int b = 4, int c = (2 + (3 * 5))) { return a + b + c; }");
    assert(declaration);
    auto explicit_args = session.submit("sum(1, 2, 3)");
    assert(explicit_args);
    assert(explicit_args->has_value);
    assert((signed_value(explicit_args->value)) == (6));
    auto partial = session.submit("sum(1, 2)");
    assert(partial);
    assert(partial->has_value);
    assert((signed_value(partial->value)) == (20));
    auto defaults = session.submit("sum(1)");
    assert(defaults);
    assert(defaults->has_value);
    assert((signed_value(defaults->value)) == (22));
    assert(!(session.submit("sum()")));
    assert(!(session.submit("sum(1, 2, 3, 4)")));
}

void DefaultsAreConvertedToDeclaredType() {
    Session session;
    auto declaration = session.submit("double as_double(double value = 7 / 2) { return value; }");
    assert(declaration);
    auto result = session.submit("as_double()");
    assert(result);
    assert(result->has_value);
    assert((result->value.kind) == (K::F64));
    assert((float_value(result->value)) == (3.0));
    auto explicit_arg = session.submit("as_double(9)");
    assert(explicit_arg);
    assert(explicit_arg->has_value);
    assert((float_value(explicit_arg->value)) == (9.0));
}

void RejectsNontrailingAndMalformedDefaults() {
    Session session;
    assert(!(session.submit("int bad(int a = 1, int b) { return a + b; }")));
    assert(!(session.submit("int bad(int a = ) { return a; }")));
    assert(!(session.submit("int bad(int a = , int b = 2) { return b; }")));
    assert(!(session.submit("int bad(int a = (1 + 2) { return a; }")));
    assert(!(session.submit("int bad(int a = 1 +) { return a; }")));
    assert(!(session.submit("int bad(int a = (1 + )) { return a; }")));
    assert(!(session.submit("int bad(int a = 1,) { return a; }")));
}

void RejectsNameAndFunctionReferences() {
    Session session;
    auto variable = session.submit("int global_value = 5;");
    assert(variable);
    auto function = session.submit("int helper() { return 7; }");
    assert(function);
    assert(!(session.submit("int bad(int a = global_value) { return a; }")));
    assert(!(session.submit("int bad(int a = helper()) { return a; }")));
    assert(!(session.submit("int bad(int a, int b = a + 1) { return b; }")));
}

void ResetClearsDeclarationsAndDefaults() {
    Session session;
    auto declaration = session.submit("int value(int a = 8) { return a; }");
    assert(declaration);
    auto before = session.submit("value()");
    assert(before);
    assert(before->has_value);
    assert((signed_value(before->value)) == (8));
    session.reset();
    assert(!(session.submit("value()")));
    auto replacement = session.submit("int value(int a = 12) { return a; }");
    assert(replacement);
    auto after = session.submit("value()");
    assert(after);
    assert(after->has_value);
    assert((signed_value(after->value)) == (12));
}

} // namespace

int main() {
    ExplicitAndOmittedArguments();
    DefaultsAreConvertedToDeclaredType();
    RejectsNontrailingAndMalformedDefaults();
    RejectsNameAndFunctionReferences();
    ResetClearsDeclarationsAndDefaults();
}

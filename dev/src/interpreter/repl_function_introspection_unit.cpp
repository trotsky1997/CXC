// SPDX-License-Identifier: Apache-2.0
#include "repl_function_introspection.hpp"

#include <cassert>
#include <gtest/gtest.h>
#include <string>

using namespace cxc::interpret;

TEST(FeatureWave29, repl_function_introspection) {
    ReplFunction function;
    function.name = "calculate";
    function.result = K::I32;
    function.parameters = {{"left", K::I32}, {"right", K::I32}};

    ReplStatement declaration;
    declaration.kind = ReplStatement::Kind::declaration;
    declaration.name = "total";
    declaration.type = K::I32;
    declaration.offset = 12;
    function.body.push_back(declaration);

    ReplStatement loop;
    loop.kind = ReplStatement::Kind::for_loop;
    declaration.name = "index";
    declaration.offset = 24;
    loop.initializer.push_back(declaration);
    declaration.name = "nested";
    declaration.offset = 40;
    loop.body.push_back(declaration);
    ReplStatement step;
    step.kind = ReplStatement::Kind::assignment;
    step.name = "index";
    loop.step.push_back(step);
    function.body.push_back(loop);

    ReplStatement conditional;
    conditional.kind = ReplStatement::Kind::conditional;
    declaration.name = "total";
    declaration.offset = 60;
    conditional.otherwise.push_back(declaration);
    function.body.push_back(conditional);

    auto description = describe_repl_function(function, {});
    assert(description.name == "calculate");
    assert(description.result_type == K::I32);
    assert(description.signature == "i32 calculate(i32 left, i32 right)");
    assert(description.parameters.size() == 2);
    assert(description.parameters[0].name == "left");
    assert(description.parameters[1].type == K::I32);
    assert(description.locals.size() == 4);
    assert(description.locals[0].name == "total");
    assert(description.locals[0].depth == 0);
    assert(description.locals[1].name == "index");
    assert(description.locals[1].depth == 1);
    assert(description.locals[2].name == "nested");
    assert(description.locals[2].offset == 40);
    assert(description.locals[3].name == "total");
    assert(description.locals[3].depth == 1);
    assert(!description.has_declaration_source);
    assert(description.declaration_source ==
           "Unsupported: original declaration source was not retained.");

    // The snapshot remains valid after the input is changed.
    function.name.clear();
    function.parameters.clear();
    function.body.clear();
    assert(description.name == "calculate");
    assert(description.parameters.size() == 2);
    assert(description.locals.size() == 4);

    ReplFunction empty;
    empty.name = "empty";
    const auto empty_description = describe_repl_function(empty, {});
    assert(empty_description.signature == "i32 empty()");
    assert(empty_description.locals.empty());

    Session session;
    assert(!describe_repl_function(session, "missing"));
    assert(!format_repl_function_description(session, "missing"));
    assert(session.functions().empty());
    assert(session.variables().empty());
}

// SPDX-License-Identifier: Apache-2.0
#include "repl_function_named_context.hpp"

#include <cassert>
#include <gtest/gtest.h>
#include <limits>

namespace cxc::interpret {

// Call from the project's unit test entry point.
TEST(ReplFunctionNamedContext, Parameters) {
    ReplFunction first;
    first.name = "combine";
    first.result = K::I32;
    first.parameters = {{"left", K::I32}, {"right", K::F64}};
    first.declaration_source = "int combine(int left, double right) { return left; }";

    ReplFunction second;
    second.name = "combine";
    second.result = K::F64;
    second.parameters = {{"value", K::F64}};

    ReplFunction other;
    other.name = "combine_extra";

    const std::vector<ReplFunction> functions{first, other, second};
    const ReplTypeAliases aliases{{"real", K::F64}};
    const auto context = describe_repl_named_context(functions, "combine", aliases);
    assert(context.name == "combine");
    assert(context.entries.size() == 2);
    assert(context.entries[0].signature == "i32 combine(i32 left, real right)");
    assert(context.entries[1].signature == "real combine(real value)");
    assert(context.entries[0].result_type == K::I32);
    assert(context.entries[1].result_type == K::F64);
    assert(context.entries[0].has_declaration_source);
    assert(context.entries[0].declaration_source == first.declaration_source);
    assert(!context.entries[1].has_declaration_source);
    assert(context.entries[1].declaration_source.empty());

    const auto first_position = describe_repl_named_parameter(context, 0);
    assert(first_position.size() == 2);
    assert(first_position[0].parameter && first_position[0].parameter->name == "left");
    assert(first_position[0].parameter->type == K::I32);
    assert(first_position[1].parameter && first_position[1].parameter->name == "value");
    assert(first_position[1].parameter->type == K::F64);

    const auto second_position = describe_repl_named_parameter(context, 1);
    assert(second_position.size() == 2);
    assert(second_position[0].parameter && second_position[0].parameter->name == "right");
    assert(second_position[0].parameter->type == K::F64);
    assert(!second_position[1].parameter);
    assert(second_position[0].function.has_declaration_source);

    const auto beyond = describe_repl_named_parameter(context, std::numeric_limits<std::size_t>::max());
    assert(beyond.size() == 2 && !beyond[0].parameter && !beyond[1].parameter);
    const auto missing = describe_repl_named_context(functions, "Combine");
    assert(missing.entries.empty());
    assert(describe_repl_named_parameter(missing, 0).empty());

    ReplFunction no_parameters;
    no_parameters.name = "empty";
    const auto empty = describe_repl_named_context(std::vector<ReplFunction>{no_parameters}, "empty");
    assert(empty.entries.size() == 1);
    assert(empty.entries[0].signature == "i32 empty()");
    assert(!describe_repl_named_parameter(empty, 0)[0].parameter);
}

} // namespace cxc::interpret

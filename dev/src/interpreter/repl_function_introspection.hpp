// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "repl.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cxc::interpret {

struct ReplFunctionLocal {
    std::string name;
    K type = K::I32;
    std::size_t offset = 0;
    // Nesting depth in the statement tree, with the function body at zero.
    std::size_t depth = 0;
};

struct ReplFunctionDescription {
    std::string name;
    K result_type = K::I32;
    std::vector<ReplParameter> parameters;
    std::vector<ReplFunctionLocal> locals;
    std::string signature;
    bool has_declaration_source = false;
    std::string declaration_source;
};

// Copies declaration metadata. Does not evaluate expressions or invoke functions.
// The returned description owns its strings and collections.
ReplFunctionDescription describe_repl_function(
    const ReplFunction& function, const ReplTypeAliases& aliases);

// Looks up an exact function name. Returns nullopt when the name is absent.
std::optional<ReplFunctionDescription> describe_repl_function(
    const Session& session, std::string_view name);

// Presentation for a :describe caller. Returns nullopt for an unknown function.
std::optional<std::string> format_repl_function_description(
    const Session& session, std::string_view name);

} // namespace cxc::interpret

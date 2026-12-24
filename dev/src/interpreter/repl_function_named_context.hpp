// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "repl.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cxc::interpret {

// An owning snapshot of one matching declaration.
struct ReplNamedFunction {
    std::string name;
    K result_type = K::I32;
    std::vector<ReplParameter> parameters;
    std::string signature;
    bool has_declaration_source = false;
    std::string declaration_source;
};

struct ReplNamedContext {
    std::string name;
    std::vector<ReplNamedFunction> entries;
};

// Match exact names, retaining every matching declaration in input order.
ReplNamedContext describe_repl_named_context(
    const std::vector<ReplFunction>& functions, std::string_view name,
    const ReplTypeAliases& aliases = {});

// Session currently stores one declaration per name.
ReplNamedContext describe_repl_named_context(const Session& session, std::string_view name);

struct ReplNamedParameter {
    ReplNamedFunction function;
    // Zero-based position. Empty if this declaration has no parameter there.
    std::optional<ReplParameter> parameter;
};

// Retain all matching declarations, including those without this position.
std::vector<ReplNamedParameter> describe_repl_named_parameter(
    const ReplNamedContext& context, std::size_t position);

} // namespace cxc::interpret

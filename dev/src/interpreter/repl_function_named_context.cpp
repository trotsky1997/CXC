// SPDX-License-Identifier: Apache-2.0
#include "repl_function_named_context.hpp"
#include "cli_support.hpp"

#include <utility>

namespace cxc::interpret {
namespace {

std::string named_type_spelling(K type, const ReplTypeAliases& aliases) {
    if (type == K::I32) return "i32";
    for (const auto& alias : aliases) {
        if (alias.second == type) return alias.first;
    }
    return lowir_model::spelling(type);
}

ReplNamedFunction describe_named_function(const ReplFunction& function,
                                         const ReplTypeAliases& aliases) {
    ReplNamedFunction entry;
    entry.name = function.name;
    entry.result_type = function.result;
    entry.parameters = function.parameters;
    entry.has_declaration_source = !function.declaration_source.empty();
    entry.declaration_source = function.declaration_source;
    entry.signature = named_type_spelling(function.result, aliases) + " " + function.name + "(";
    for (std::size_t i = 0; i < function.parameters.size(); ++i) {
        if (i != 0) entry.signature += ", ";
        const auto& parameter = function.parameters[i];
        entry.signature += named_type_spelling(parameter.type, aliases) + " " + parameter.name;
        if (parameter.default_value) entry.signature += " = " + cli::render(*parameter.default_value);
    }
    entry.signature += ")";
    return entry;
}

} // namespace

ReplNamedContext describe_repl_named_context(
    const std::vector<ReplFunction>& functions, std::string_view name,
    const ReplTypeAliases& aliases) {
    ReplNamedContext context;
    context.name = std::string(name);
    for (const auto& function : functions) {
        if (function.name == context.name)
            context.entries.push_back(describe_named_function(function, aliases));
    }
    return context;
}

ReplNamedContext describe_repl_named_context(const Session& session, std::string_view name) {
    ReplNamedContext context;
    context.name = std::string(name);
    const auto& functions = session.functions();
    const auto it = functions.find(context.name);
    if (it != functions.end())
        context.entries.push_back(describe_named_function(it->second, session.types()));
    return context;
}

std::vector<ReplNamedParameter> describe_repl_named_parameter(
    const ReplNamedContext& context, std::size_t position) {
    std::vector<ReplNamedParameter> entries;
    entries.reserve(context.entries.size());
    for (const auto& function : context.entries) {
        ReplNamedParameter entry;
        entry.function = function;
        if (position < function.parameters.size())
            entry.parameter = function.parameters[position];
        entries.push_back(std::move(entry));
    }
    return entries;
}

} // namespace cxc::interpret

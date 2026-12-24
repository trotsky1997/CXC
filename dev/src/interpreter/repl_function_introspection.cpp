// SPDX-License-Identifier: Apache-2.0
#include "repl_function_introspection.hpp"
#include "cli_support.hpp"

namespace cxc::interpret {
namespace {

std::string type_name(K type, const ReplTypeAliases& aliases) {
    if (type == K::I32) return "i32";
    // The public Session interface exposes aliases for scalar kinds. Use the
    // first matching alias in map order when no built-in spelling is known.
    for (const auto& [name, alias_type] : aliases) {
        if (alias_type == type) return name;
    }
    return lowir_model::spelling(type);
}

void collect_locals(const std::vector<ReplStatement>& statements,
                    std::size_t depth, std::vector<ReplFunctionLocal>& locals) {
    for (const auto& statement : statements) {
        if (statement.kind == ReplStatement::Kind::declaration) {
            locals.push_back({statement.name, statement.type, statement.offset, depth});
        }
        // Initializers and steps belong to the loop's statement tree. Visit
        // declarations even in branches that would never execute.
        if (!statement.initializer.empty())
            collect_locals(statement.initializer, depth + 1, locals);
        if (!statement.body.empty())
            collect_locals(statement.body, depth + 1, locals);
        if (!statement.otherwise.empty())
            collect_locals(statement.otherwise, depth + 1, locals);
        if (!statement.step.empty())
            collect_locals(statement.step, depth + 1, locals);
    }
}

} // namespace

ReplFunctionDescription describe_repl_function(
    const ReplFunction& function, const ReplTypeAliases& aliases) {
    ReplFunctionDescription description;
    description.name = function.name;
    description.result_type = function.result;
    description.parameters = function.parameters;
    description.signature = type_name(function.result, aliases) + " " + function.name + "(";
    for (std::size_t i = 0; i < function.parameters.size(); ++i) {
        if (i) description.signature += ", ";
        const auto& parameter = function.parameters[i];
        description.signature += type_name(parameter.type, aliases) + " " + parameter.name;
        if (parameter.default_value) description.signature += " = " + cli::render(*parameter.default_value);
    }
    description.signature += ")";
    collect_locals(function.body, 0, description.locals);

    description.has_declaration_source=!function.declaration_source.empty();
    description.declaration_source=description.has_declaration_source?function.declaration_source:
        "Unsupported: original declaration source was not retained.";
    return description;
}

std::optional<ReplFunctionDescription> describe_repl_function(
    const Session& session, std::string_view name) {
    const auto& functions = session.functions();
    const auto it = functions.find(std::string(name));
    if (it == functions.end()) return std::nullopt;
    return describe_repl_function(it->second, session.types());
}

std::optional<std::string> format_repl_function_description(
    const Session& session, std::string_view name) {
    const auto description = describe_repl_function(session, name);
    if (!description) return std::nullopt;
    std::string output = description->signature + "\nDeclaration source\n" +
                         description->declaration_source;
    if (!description->locals.empty()) {
        output += "\nLocals";
        for (const auto& local : description->locals) {
            output += "\n  " + type_name(local.type, session.types()) + " " + local.name;
            output += " (offset " + std::to_string(local.offset) + ")";
        }
    }
    return output;
}

} // namespace cxc::interpret

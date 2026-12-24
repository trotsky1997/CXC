// SPDX-License-Identifier: Apache-2.0
#include "repl.hpp"

#include <set>
#include <utility>

namespace cxc::interpret {
namespace {

bool at(const std::vector<Token>& t, std::size_t p, std::string_view text) {
    return p < t.size() && t[p].text == text;
}
bool identifier(const Token& t) {
    if (t.kind != TokenKind::identifier) return false;
    static const std::set<std::string> reserved = {
        "bool", "char", "short", "int", "long", "signed", "unsigned", "float", "double",
        "void", "const", "auto", "if", "else", "return", "while", "for", "do", "switch",
        "case", "break", "continue", "goto", "true", "false", "using", "string", "std"
    };
    return reserved.count(t.text) == 0;
}
template<class T>
Result<T> syntax(const std::vector<Token>& t, std::size_t p, std::string message) {
    if (p < t.size()) message += " at byte " + std::to_string(t[p].offset);
    return Result<T>::failure(ErrorCode::syntax, std::move(message));
}

Result<Scalar> parse_default(const std::vector<Token>& tokens, std::size_t& cursor, K type) {
    const auto first = cursor;
    std::size_t depth = 0;
    while (cursor < tokens.size() && tokens[cursor].kind != TokenKind::end) {
        if (at(tokens, cursor, "(") ) {
            ++depth;
        } else if (at(tokens, cursor, ")")) {
            if (depth == 0) break;
            --depth;
        } else if (at(tokens, cursor, ",") && depth == 0) {
            break;
        }
        ++cursor;
    }
    if (cursor == first) return syntax<Scalar>(tokens, first, "expected default expression");
    if (depth != 0 || cursor >= tokens.size() || tokens[cursor].kind == TokenKind::end)
        return syntax<Scalar>(tokens, cursor, "unterminated default expression");

    const Lookup lookup = [](const std::string&) {
        return Result<Scalar>::failure(ErrorCode::unsupported, "name references are not allowed in default arguments");
    };
    const Invoke invoke = [](const std::string&, const std::vector<Scalar>&) {
        return Result<Scalar>::failure(ErrorCode::unsupported, "function calls are not allowed in default arguments");
    };
    const ArrayLookup subscript = [](const std::string&, Scalar) {
        return Result<Scalar>::failure(ErrorCode::unsupported, "array references are not allowed in default arguments");
    };
    auto value = evaluate_expression(tokens, first, cursor, lookup, invoke, subscript);
    if (!value) return value;
    return convert_repl_value(*value, type);
}

} // namespace

Result<K> parse_repl_type(const std::vector<Token>& tokens, std::size_t& cursor,
                         const ReplTypeAliases* aliases) {
    const auto start = cursor;
    auto p = cursor;
    K type;
    if (at(tokens, p, "bool")) { type = K::I1; ++p; }
    else if (at(tokens, p, "char")) { type = K::I8; ++p; }
    else if (at(tokens, p, "short")) {
        type = K::I16; ++p;
        if (at(tokens, p, "int")) ++p;
    } else if (at(tokens, p, "int")) { type = K::I32; ++p; }
    else if (at(tokens, p, "long")) {
        type = K::I64; ++p;
        if (at(tokens, p, "long")) ++p;
        if (at(tokens, p, "int")) ++p;
    } else if (at(tokens, p, "float")) { type = K::F32; ++p; }
    else if (at(tokens, p, "double")) { type = K::F64; ++p; }
    else if (aliases && p < tokens.size()) {
        const auto found = aliases->find(tokens[p].text);
        if (found == aliases->end()) return syntax<K>(tokens, start, "expected supported scalar type or alias");
        type = found->second; ++p;
    } else return syntax<K>(tokens, start, "expected supported scalar type");
    cursor = p;
    return Result<K>::success(type);
}

Result<ReplFunction> parse_repl_function(const std::vector<Token>& tokens,const ReplTypeAliases* aliases) {
    ReplFunction fn;
    std::size_t p = 0;
    auto result = parse_repl_type(tokens, p, aliases);
    if (!result) return Result<ReplFunction>::failure(result.error);
    fn.result = *result;
    if (p >= tokens.size() || !identifier(tokens[p]))
        return syntax<ReplFunction>(tokens, p, "expected function name");
    fn.name = tokens[p++].text;
    if (aliases && aliases->count(fn.name))
        return syntax<ReplFunction>(tokens, p-1, "function name belongs to a type alias");
    if (!at(tokens, p, "(")) return syntax<ReplFunction>(tokens, p, "expected '('");
    ++p;
    std::set<std::string> names;
    bool saw_default = false;
    if (!at(tokens, p, ")")) {
        if (at(tokens, p, "void") && at(tokens, p + 1, ")")) ++p;
        else {
            for (;;) {
                auto type = parse_repl_type(tokens, p, aliases);
                if (!type) return Result<ReplFunction>::failure(type.error);
                if (p >= tokens.size() || !identifier(tokens[p]))
                    return syntax<ReplFunction>(tokens, p, "expected parameter name");
                if (!names.insert(tokens[p].text).second)
                    return syntax<ReplFunction>(tokens, p, "duplicate parameter");
                if (aliases && aliases->count(tokens[p].text))
                    return syntax<ReplFunction>(tokens, p, "parameter cannot shadow a type alias");
                if (fn.parameters.size() >= 256)
                    return Result<ReplFunction>::failure(ErrorCode::limit, "parameter limit exceeded");
                ReplParameter parameter{tokens[p++].text, *type, std::nullopt};
                if (at(tokens, p, "=")) {
                    ++p;
                    auto value = parse_default(tokens, p, *type);
                    if (!value) return Result<ReplFunction>::failure(value.error);
                    parameter.default_value = *value;
                    saw_default = true;
                } else if (saw_default) {
                    return syntax<ReplFunction>(tokens, p, "parameter without default follows a default parameter");
                }
                fn.parameters.push_back(std::move(parameter));
                if (!at(tokens, p, ",")) break;
                ++p;
            }
        }
    }
    if (!at(tokens, p, ")")) return syntax<ReplFunction>(tokens, p, "expected ')' after parameters");
    ++p;
    auto body = parse_repl_body(tokens, p, aliases);
    if (!body) return Result<ReplFunction>::failure(body.error);
    fn.body = std::move(*body);
    if (at(tokens, p, ";")) ++p;
    if (p < tokens.size() && tokens[p].kind != TokenKind::end)
        return syntax<ReplFunction>(tokens, p, "unexpected tokens after function body");
    if (p < tokens.size() && p + 1 != tokens.size())
        return syntax<ReplFunction>(tokens, p, "unexpected tokens after end of input");
    if (fn.body.size() == 1 && fn.body.front().kind == ReplStatement::Kind::return_value)
        fn.expression = fn.body.front().expression;
    return Result<ReplFunction>::success(std::move(fn));
}

} // namespace cxc::interpret

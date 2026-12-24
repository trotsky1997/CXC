// SPDX-License-Identifier: Apache-2.0
#include "repl.hpp"

#include <map>
#include <memory>
#include <set>
#include <utility>

namespace cxc::interpret {
namespace {
template<class T>
Result<T> failure(ErrorCode code, std::string message) {
    return Result<T>::failure(code, std::move(message));
}
struct ParseError { Error error; };

class BodyParser {
    const std::vector<Token>& t_;
    std::size_t& p_;
    const ReplTypeAliases* aliases_;
    std::size_t count_ = 0;
    std::vector<ReplConstantValues> constexpr_scopes_;
    const Scalar* constexpr_value(std::string_view name) const {
        for (auto scope = constexpr_scopes_.rbegin(); scope != constexpr_scopes_.rend(); ++scope) {
            if (auto value = scope->find(name); value != scope->end()) return &value->second;
        }
        return nullptr;
    }
    ReplConstantValues visible_constants() const {
        ReplConstantValues visible;
        for (const auto& scope : constexpr_scopes_)
            for (const auto& [name, value] : scope) visible.insert_or_assign(name, value);
        return visible;
    }
    bool at(std::string_view s) const { return p_ < t_.size() && t_[p_].text == s; }
    bool eat(std::string_view s) { if (!at(s)) return false; ++p_; return true; }
    [[noreturn]] void fail(std::string message, ErrorCode code = ErrorCode::syntax) const {
        if (p_ < t_.size()) message += " at byte " + std::to_string(t_[p_].offset);
        throw ParseError{{code, std::move(message)}};
    }
    void require(std::string_view s) { if (!eat(s)) fail("expected '" + std::string(s) + "'"); }
    static int precedence(std::string_view op) {
        if (op == "||") return 1;
        if (op == "&&") return 2;
        if (op == "|") return 3;
        if (op == "^") return 4;
        if (op == "&") return 5;
        if (op == "==" || op == "!=") return 6;
        if (op == "<" || op == "<=" || op == ">" || op == ">=") return 7;
        if (op == "<<" || op == ">>") return 8;
        if (op == "+" || op == "-") return 9;
        if (op == "*" || op == "/" || op == "%") return 10;
        return 0;
    }
    void expression(int minimum, unsigned depth) {
        if (depth > 128) fail("expression nesting limit exceeded", ErrorCode::limit);
        if (eat("+") || eat("-") || eat("!") || eat("~")) expression(11, depth + 1);
        else if (eat("(")) { expression(1, depth + 1); require(")"); }
        else if (p_ < t_.size() && t_[p_].kind == TokenKind::number) ++p_;
        else if (p_ < t_.size() && t_[p_].kind == TokenKind::identifier) {
            ++p_;
            if (eat("(")) {
                if (!eat(")")) {
                    do { expression(1, depth + 1); } while (eat(","));
                    require(")");
                }
            } else if (eat("[")) {
                expression(1, depth + 1);
                require("]");
            }
        } else fail("expected scalar expression");
        while (p_ < t_.size() && precedence(t_[p_].text) >= minimum) {
            int prec = precedence(t_[p_].text);
            ++p_;
            expression(prec + 1, depth + 1);
        }
        if (minimum == 1 && eat("?")) {
            expression(1, depth + 1);
            require(":");
            expression(1, depth + 1);
        }
    }
    std::vector<Token> read_expression(std::string_view terminator) {
        auto first = p_;
        expression(1, 0);
        auto last = p_;
        if (!eat(terminator)) fail("unsupported expression syntax or missing '" + std::string(terminator) + "'");
        return {t_.begin() + static_cast<std::ptrdiff_t>(first), t_.begin() + static_cast<std::ptrdiff_t>(last)};
    }
    Scalar integral_constant(const std::vector<Token>& tokens, std::string_view context) const {
        for (const auto& token : tokens) {
            if (token.kind == TokenKind::identifier && token.text != "true" && token.text != "false" &&
                !constexpr_value(token.text))
                fail(std::string(context) + " requires a constant integral expression", ErrorCode::type);
        }
        Lookup lookup = [this, context](const std::string& name) {
            if (const auto* value = constexpr_value(name)) return Result<Scalar>::success(*value);
            return failure<Scalar>(ErrorCode::type,
                                   std::string(context) + " requires a constant integral expression");
        };
        Invoke invoke = [](const std::string&, const std::vector<Scalar>&) {
            return failure<Scalar>(ErrorCode::type, "calls are not allowed in case labels");
        };
        auto value = evaluate_expression(tokens, 0, tokens.size(), lookup, invoke);
        if (!value) throw ParseError{value.error};
        if (!integer_kind(value->kind)) fail(std::string(context) + " requires an integral value", ErrorCode::type);
        return *value;
    }
    bool local_name() const {
        if (p_ >= t_.size() || t_[p_].kind != TokenKind::identifier) return false;
        static const std::set<std::string> reserved = {
            "const", "constexpr", "auto", "bool", "char", "short", "int", "long", "float", "double",
            "signed", "unsigned", "void", "static", "for", "do", "switch", "case", "default",
            "goto", "if", "else", "return", "while", "break", "continue", "using", "true", "false"
        };
        return !reserved.count(t_[p_].text);
    }
    ReplStatement simple(std::string_view terminator, bool allow_declaration) {
        if (p_ >= t_.size() || t_[p_].kind == TokenKind::end) fail("expected statement");
        ReplStatement s;
        s.offset = t_[p_].offset;
        using Kind = ReplStatement::Kind;
        if (at("for") || at("do") || at("switch") || at("case") || at("default") ||
            at("goto") || at("static") || at("unsigned") || at("signed") ||
            at("void") || at("if") || at("else") || at("return") ||
            at("while") || at("break") || at("continue") || at("using"))
            fail("unsupported function statement", ErrorCode::unsupported);
        const auto start = p_;
        const bool constant = eat("constexpr");
        s.read_only = constant || eat("const");
        s.inferred = eat("auto");
        bool declaration = s.inferred;
        if (!s.inferred) {
            auto type = parse_repl_type(t_, p_, aliases_);
            if (type) {
                declaration = true;
                s.type = *type;
            }
        }
        if (declaration) {
            if (!allow_declaration) fail("declaration requires a nested block here");
            s.kind = Kind::declaration;
            if (eat("const")) {
                if (s.read_only) fail("duplicate const qualifier");
                s.read_only = true;
            }
            s.reference = eat("&");
            if (constant && (s.reference || s.inferred))
                fail("constexpr local requires an explicit scalar type", ErrorCode::type);
            if (!local_name()) fail("expected local name");
            s.name = t_[p_++].text;
            if (aliases_ && aliases_->count(s.name)) fail("local cannot shadow a type alias", ErrorCode::type);
            if (eat("[")) {
                if (constant) fail("constexpr local arrays are unsupported", ErrorCode::unsupported);
                if (s.inferred || s.reference) fail("array requires an explicit scalar element type", ErrorCode::type);
                const auto extent=integral_constant(read_expression("]"), "array extent");
                const auto count=extent.kind==K::I1?std::int64_t(truth(extent)):signed_value(extent);
                if(count<=0 || static_cast<std::uint64_t>(count)>repl_array_max_elements)
                    fail("fixed array extent is out of range",ErrorCode::limit);
                s.array_extent=static_cast<std::size_t>(count);
                const bool explicit_initializer=eat("=");
                if(eat("{")) {
                    s.array_value_initialize=true;
                    while(!eat("}")) {
                        if(s.array_initializers.size()>=s.array_extent)
                            fail("too many array initializers",ErrorCode::bounds);
                        const auto first=p_;
                        expression(1,0);
                        s.array_initializers.emplace_back(t_.begin()+static_cast<std::ptrdiff_t>(first),
                            t_.begin()+static_cast<std::ptrdiff_t>(p_));
                        if(eat("}")) break;
                        require(",");
                    }
                } else if(explicit_initializer) fail("array requires braced initialization",ErrorCode::unsupported);
                if(s.read_only && !s.array_value_initialize)
                    fail("const array requires an initializer",ErrorCode::type);
                require(terminator);
                return s;
            }
            const bool copy = eat("=");
            if (eat("{")) {
                if (s.inferred || s.reference)
                    fail("scalar list initialization requires an explicit value type", ErrorCode::type);
                s.list_initialization = true;
                if (!eat("}")) s.expression = read_expression("}");
                require(terminator);
            } else if (copy) s.expression = read_expression(terminator);
            else {
                if (s.read_only || s.inferred || s.reference)
                    fail("const, auto and reference locals require an initializer", ErrorCode::type);
                require(terminator);
            }
            if (constant) {
                if (!integer_kind(s.type)) fail("constexpr local requires an integral type", ErrorCode::type);
                Scalar value{};
                value.kind = s.type;
                if (!s.expression.empty()) value = integral_constant(s.expression, "constexpr local");
                auto converted = s.list_initialization ? convert_repl_list_element(value, s.type)
                                                       : convert_repl_value(value, s.type);
                if (!converted) throw ParseError{converted.error};
                if (constexpr_scopes_.empty()) constexpr_scopes_.emplace_back();
                constexpr_scopes_.back().insert_or_assign(s.name, *converted);
            }
            if (s.reference) {
                auto reference = repl_reference_name(s.expression);
                if (!reference) fail(reference.error.message, reference.error.code);
                s.reference_name = std::move(*reference);
                if (!s.reference_name && !s.read_only)
                    fail("mutable reference requires a local scalar lvalue", ErrorCode::type);
            }
        } else {
            if (s.read_only) fail("expected supported scalar type after const", ErrorCode::type);
            p_ = start;
            const bool prefix_array = repl_increment(t_[p_].text);
            const auto array_name = p_ + (prefix_array ? 1 : 0);
            if(array_name+1<t_.size() && t_[array_name].kind==TokenKind::identifier && t_[array_name+1].text=="[") {
                const auto prefix_operator=t_[p_].text;
                p_=array_name+2;
                auto index=read_expression("]");
                const bool postfix=p_<t_.size() && repl_increment(t_[p_].text);
                const auto assignment=p_<t_.size()?repl_assignment_operator(t_[p_].text):std::nullopt;
                if(prefix_array || postfix || assignment) {
                    s.kind=Kind::assignment;
                    s.name=t_[array_name].text;
                    s.array_index=std::move(index);
                    s.increment=prefix_array||postfix;
                    if(s.increment) {
                        const auto op=prefix_array?prefix_operator:t_[p_++].text;
                        s.array_operation=op=="++"?"+":"-";
                        s.expression={{TokenKind::number,"1",s.offset}};
                        require(terminator);
                    } else {
                        s.array_operation=std::string(*assignment);
                        ++p_;
                        s.expression=read_expression(terminator);
                    }
                    return s;
                }
                p_=start;
            }
            if (p_ + 1 < t_.size() && repl_increment(t_[p_].text) && t_[p_ + 1].kind == TokenKind::identifier) {
                s.kind = Kind::assignment;
                s.increment = true;
                s.name = t_[p_ + 1].text;
                s.expression = repl_increment_expression(t_[p_ + 1], t_[p_].text);
                p_ += 2;
                require(terminator);
            } else if (p_ + 1 < t_.size() && t_[p_].kind == TokenKind::identifier && repl_increment(t_[p_ + 1].text)) {
                s.kind = Kind::assignment;
                s.increment = true;
                s.name = t_[p_].text;
                s.expression = repl_increment_expression(t_[p_], t_[p_ + 1].text);
                p_ += 2;
                require(terminator);
            } else if (p_ + 1 < t_.size() && t_[p_].kind == TokenKind::identifier && repl_assignment_operator(t_[p_ + 1].text)) {
                s.kind = Kind::assignment;
                const auto name = t_[p_];
                const auto operation = *repl_assignment_operator(t_[p_ + 1].text);
                s.name = name.text;
                p_ += 2;
                s.expression = repl_update_expression(name, operation, read_expression(terminator));
            } else {
                s.kind = Kind::expression;
                s.expression = read_expression(terminator);
            }
        }
        return s;
    }
    std::vector<ReplStatement> switch_block(unsigned depth, unsigned loop_depth, unsigned switch_depth) {
        if (depth > 64) fail("block nesting limit exceeded", ErrorCode::limit);
        require("{");
        std::vector<ReplStatement> out;
        std::set<std::int64_t> values;
        bool has_default = false;
        bool has_label = false;
        while (!eat("}")) {
            if (at("case") || at("default")) {
                if (++count_ > 8192) fail("statement size limit exceeded", ErrorCode::limit);
                ReplStatement label;
                label.offset = t_[p_].offset;
                if (eat("case")) {
                    label.kind = ReplStatement::Kind::case_label;
                    label.expression = read_expression(":");
                    label.case_value = integral_constant(label.expression, "case");
                    if (!values.insert(signed_value(label.case_value)).second) fail("duplicate case value");
                } else {
                    require("default");
                    if (has_default) fail("duplicate default label");
                    has_default = true;
                    label.kind = ReplStatement::Kind::default_label;
                    require(":");
                }
                has_label = true;
                out.push_back(std::move(label));
            } else {
                if (!has_label) fail("expected case or default label in switch");
                // A later label could bypass an initialized declaration.
                out.push_back(statement(depth + 1, loop_depth, switch_depth, false));
            }
        }
        return out;
    }
    ReplStatement statement(unsigned depth, unsigned loop_depth, unsigned switch_depth,
                            bool allow_declaration = true) {
        if (depth > 64 || ++count_ > 8192) fail("statement nesting or size limit exceeded", ErrorCode::limit);
        if (p_ >= t_.size() || t_[p_].kind == TokenKind::end) fail("expected statement");
        ReplStatement s;
        s.offset = t_[p_].offset;
        using Kind = ReplStatement::Kind;
        if (at("static_assert")) {
            const auto begin = p_;
            while (p_ < t_.size() && !at(";") && !at("}")) ++p_;
            require(";");
            const auto constants = visible_constants();
            const auto result = check_repl_static_assert({
                t_.begin() + static_cast<std::ptrdiff_t>(begin),
                t_.begin() + static_cast<std::ptrdiff_t>(p_)}, constants);
            if (!result) throw ParseError{result.error};
            // A successful declaration has no runtime effect.
            s.kind = Kind::block;
        } else if (at("{")) {
            s.kind = Kind::block;
            s.body = block(depth + 1, loop_depth, switch_depth);
        } else if (eat("if")) {
            s.kind = Kind::conditional;
            require("(");
            s.expression = read_expression(")");
            s.body.push_back(statement(depth + 1, loop_depth, switch_depth));
            if (eat("else")) s.otherwise.push_back(statement(depth + 1, loop_depth, switch_depth));
        } else if (eat("while")) {
            s.kind = Kind::while_loop;
            require("(");
            s.expression = read_expression(")");
            s.body = block(depth + 1, loop_depth + 1, switch_depth);
        } else if (eat("for")) {
            constexpr_scopes_.emplace_back();
            s.kind = Kind::for_loop;
            require("(");
            if (!eat(";")) s.initializer.push_back(simple(";", true));
            if (!eat(";")) s.expression = read_expression(";");
            if (!eat(")")) s.step.push_back(simple(")", false));
            s.body = block(depth + 1, loop_depth + 1, switch_depth);
            constexpr_scopes_.pop_back();
        } else if (eat("do")) {
            s.kind = Kind::do_loop;
            s.body = block(depth + 1, loop_depth + 1, switch_depth);
            require("while");
            require("(");
            s.expression = read_expression(")");
            require(";");
        } else if (eat("switch")) {
            s.kind = Kind::switch_statement;
            require("(");
            s.expression = read_expression(")");
            s.body = switch_block(depth + 1, loop_depth, switch_depth + 1);
        } else if (at("case") || at("default")) {
            fail("case and default labels must be directly inside a switch");
        } else if (at("break") || at("continue")) {
            if (at("break") && !loop_depth && !switch_depth) fail("break outside loop or switch");
            if (at("continue") && !loop_depth) fail("continue outside loop");
            s.kind = eat("break") ? Kind::break_loop : Kind::continue_loop;
            if (s.kind == Kind::continue_loop) require("continue");
            require(";");
        } else if (eat("return")) {
            s.kind = Kind::return_value;
            s.expression = read_expression(";");
        } else {
            return simple(";", allow_declaration);
        }
        return s;
    }
public:
    BodyParser(const std::vector<Token>& t, std::size_t& p, const ReplTypeAliases* aliases)
        : t_(t), p_(p), aliases_(aliases) {}
    std::vector<ReplStatement> block(unsigned depth, unsigned loop_depth = 0, unsigned switch_depth = 0) {
        if (depth > 64) fail("block nesting limit exceeded", ErrorCode::limit);
        require("{");
        constexpr_scopes_.emplace_back();
        std::vector<ReplStatement> out;
        while (!eat("}")) out.push_back(statement(depth + 1, loop_depth, switch_depth));
        constexpr_scopes_.pop_back();
        return out;
    }
};

// A binding owns or aliases a cell. The cell survives shadowing of its name.
struct LocalCell {
    K type;
    std::optional<Scalar> value;
};
struct Local {
    std::shared_ptr<LocalCell> cell;
    bool read_only = false;
    std::optional<ReplArray> array;
};
using Scope = std::map<std::string, Local>;

struct Flow {
    enum class Kind { normal, returned, break_loop, continue_loop };
    Kind kind = Kind::normal;
    Scalar value{};
};

class FunctionExecutor {
    std::vector<Scope> scopes_;
    const Lookup& globals_;
    const Invoke& invoke_;
    const ArrayLookup& subscript_;
    ReplExecutionBudget& budget_;

    struct ScopeGuard {
        std::vector<Scope>& scopes;
        explicit ScopeGuard(std::vector<Scope>& s) : scopes(s) { scopes.emplace_back(); }
        ~ScopeGuard() { scopes.pop_back(); }
        ScopeGuard(const ScopeGuard&) = delete;
        ScopeGuard& operator=(const ScopeGuard&) = delete;
    };
    Local* find(const std::string& name) {
        for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
            auto found = it->find(name);
            if (found != it->end()) return &found->second;
        }
        return nullptr;
    }
    Result<Scalar> evaluate(const std::vector<Token>& tokens, const Scalar* prior_element=nullptr) {
        Lookup lookup = [this,prior_element](const std::string& name) -> Result<Scalar> {
            if(prior_element && name==std::string_view("\x1f" "array-element")) return Result<Scalar>::success(*prior_element);
            auto local = find(name);
            if (local) {
                if(local->array) return failure<Scalar>(ErrorCode::type,"local array requires a subscript: "+name);
                if (!local->cell->value) return failure<Scalar>(ErrorCode::uninitialized, "uninitialized local: " + name);
                return Result<Scalar>::success(*local->cell->value);
            }
            if (globals_) return globals_(name);
            return failure<Scalar>(ErrorCode::missing_symbol, "unknown variable: " + name);
        };
        ArrayLookup elements = [this](const std::string& name, Scalar index) {
            if(auto local=find(name)) {
                if(local->array) return read_repl_array(*local->array,index);
                return failure<Scalar>(ErrorCode::type,"local scalar cannot be indexed: "+name);
            }
            if (!subscript_) return failure<Scalar>(ErrorCode::missing_symbol, "unknown array: " + name);
            return subscript_(name, index);
        };
        return evaluate_expression(tokens, 0, tokens.size(), lookup, invoke_, elements);
    }
    bool consume_statement() {
        if (!budget_.statements) return false;
        --budget_.statements;
        return true;
    }
    Result<Flow> declare(const ReplStatement& s) {
        if (scopes_.back().count(s.name)) return failure<Flow>(ErrorCode::type, "duplicate local: " + s.name);
        if(s.array_extent) return declare_array(s);
        if (s.reference) {
            if (s.reference_name) {
                const auto& target_name = *s.reference_name;
                if (target_name == s.name)
                    return failure<Flow>(ErrorCode::type, "reference cannot bind to itself: " + s.name);
                auto target = find(target_name);
                if (!target || target->array)
                    return failure<Flow>(ErrorCode::type, "reference requires a visible local scalar or parameter: " + target_name);
                if (s.inferred || s.type == target->cell->type) {
                    if (!s.read_only && target->read_only)
                        return failure<Flow>(ErrorCode::type, "mutable reference to read-only local: " + target_name);
                    Local binding{target->cell, s.read_only};
                    scopes_.back().emplace(s.name, std::move(binding));
                    return Result<Flow>::success({});
                }
                if (!s.read_only)
                    return failure<Flow>(ErrorCode::type, "reference type mismatch: " + s.name);
            }
            if (!s.read_only)
                return failure<Flow>(ErrorCode::type, "mutable reference cannot bind a temporary");
            // A const reference owns its materialized temporary for the duration
            // of this lexical binding. Later aliases share that cell as usual.
            auto cell = std::make_shared<LocalCell>(LocalCell{s.type, std::nullopt});
            scopes_.back().emplace(s.name, Local{cell, true});
            auto value = evaluate(s.expression);
            if (!value) return Result<Flow>::failure(value.error);
            if (s.inferred) cell->type = value->kind;
            auto converted = convert_repl_value(*value, cell->type);
            if (!converted) return Result<Flow>::failure(converted.error);
            cell->value = *converted;
        } else {
            // The new owner is in scope during its initializer, including when
            // it shadows an outer owner. Reading it before initialization fails.
            auto cell = std::make_shared<LocalCell>(LocalCell{s.type, std::nullopt});
            scopes_.back().emplace(s.name, Local{cell, s.read_only});
            if (!s.expression.empty() || s.list_initialization) {
                auto value = s.expression.empty() ? make_integer(K::I32, 0) : evaluate(s.expression);
                if (!value) return Result<Flow>::failure(value.error);
                if (s.inferred) cell->type = value->kind;
                auto converted = s.list_initialization ? convert_repl_list_element(*value, cell->type)
                                                       : convert_repl_value(*value, cell->type);
                if (!converted) return Result<Flow>::failure(converted.error);
                cell->value = *converted;
            } else if (s.read_only || s.inferred) {
                return failure<Flow>(ErrorCode::type, "local requires an initializer: " + s.name);
            }
        }
        return Result<Flow>::success({});
    }
    Result<Flow> declare_array(const ReplStatement& s) {
        if(s.array_extent>budget_.statements) return failure<Flow>(ErrorCode::limit,"array initialization budget exceeded");
        budget_.statements-=s.array_extent;
        auto made=make_repl_array(s.type,s.array_extent,false,false,{});
        if(!made) return Result<Flow>::failure(made.error);
        auto& array=*scopes_.back().emplace(s.name,Local{nullptr,s.read_only,std::move(*made)}).first->second.array;
        if(s.array_value_initialize) {
            std::size_t i=0;
            for(const auto& initializer:s.array_initializers) {
                auto value=evaluate(initializer);
                if(!value) return Result<Flow>::failure(value.error);
                auto converted=convert_repl_value(*value,array.element_type);
                if(!converted) return Result<Flow>::failure(converted.error);
                array.elements[i++]=*converted;
            }
            auto zero=make_integer(K::I32,0);
            if(!zero) return Result<Flow>::failure(zero.error);
            auto converted=convert_repl_value(*zero,array.element_type);
            if(!converted) return Result<Flow>::failure(converted.error);
            for(;i<array.elements.size();++i) array.elements[i]=*converted;
        }
        array.read_only=s.read_only;
        return Result<Flow>::success({});
    }
    Result<Flow> update_array(Local& local,const ReplStatement& s) {
        if(!local.array) return failure<Flow>(ErrorCode::type,"local scalar cannot be indexed: "+s.name);
        auto& array=*local.array;
        if(array.read_only) return failure<Flow>(ErrorCode::type,"array is read-only: "+s.name);
        if(s.increment && array.element_type==K::I1) return failure<Flow>(ErrorCode::type,"increment of bool is unsupported");
        auto index=evaluate(s.array_index);
        if(!index) return Result<Flow>::failure(index.error);
        Result<Scalar> value;
        if(s.array_operation.empty()) value=evaluate(s.expression);
        else {
            auto previous=read_repl_array(array,*index);
            if(!previous) return Result<Flow>::failure(previous.error);
            const Token stored{TokenKind::identifier,"\x1f" "array-element",s.offset};
            value=evaluate(repl_update_expression(stored,s.array_operation,s.expression),&*previous);
        }
        if(!value) return Result<Flow>::failure(value.error);
        auto written=write_repl_array(array,*index,*value);
        if(!written) return Result<Flow>::failure(written.error);
        return Result<Flow>::success({});
    }
    Result<Flow> sequence(const std::vector<ReplStatement>& statements) {
        for (const auto& s : statements) {
            auto result = statement(s);
            if (!result || result->kind != Flow::Kind::normal) return result;
        }
        return Result<Flow>::success({});
    }
    Result<Flow> scoped(const std::vector<ReplStatement>& statements) {
        ScopeGuard guard(scopes_);
        return sequence(statements);
    }
    Result<Flow> execute_switch(const ReplStatement& s) {
        auto condition = evaluate(s.expression);
        if (!condition) return Result<Flow>::failure(condition.error);
        if (!integer_kind(condition->kind)) return failure<Flow>(ErrorCode::type, "switch requires an integral condition");
        const auto key = signed_value(*condition);
        std::size_t selected = s.body.size();
        std::size_t fallback = s.body.size();
        using Kind = ReplStatement::Kind;
        for (std::size_t i = 0; i < s.body.size(); ++i) {
            const auto& label = s.body[i];
            if (label.kind == Kind::case_label && signed_value(label.case_value) == key) {
                selected = i;
                break;
            }
            if (label.kind == Kind::default_label) fallback = i;
        }
        if (selected == s.body.size()) selected = fallback;
        ScopeGuard guard(scopes_);
        for (std::size_t i = selected; i < s.body.size(); ++i) {
            auto flow = statement(s.body[i]);
            if (!flow) return flow;
            if (flow->kind == Flow::Kind::break_loop) return Result<Flow>::success({});
            if (flow->kind != Flow::Kind::normal) return flow;
        }
        return Result<Flow>::success({});
    }
    Result<Flow> execute_while(const ReplStatement& s) {
        for (;;) {
            if (!consume_statement()) return failure<Flow>(ErrorCode::limit, "statement budget exceeded");
            auto condition = evaluate(s.expression);
            if (!condition) return Result<Flow>::failure(condition.error);
            if (!truth(*condition)) return Result<Flow>::success({});
            auto flow = scoped(s.body);
            if (!flow) return flow;
            switch (flow->kind) {
            case Flow::Kind::returned: return flow;
            case Flow::Kind::break_loop: return Result<Flow>::success({});
            case Flow::Kind::continue_loop:
            case Flow::Kind::normal: break;
            }
        }
    }
    Result<Flow> execute_for(const ReplStatement& s) {
        ScopeGuard guard(scopes_);
        auto init = sequence(s.initializer);
        if (!init || init->kind != Flow::Kind::normal) return init;
        for (;;) {
            if (!consume_statement()) return failure<Flow>(ErrorCode::limit, "statement budget exceeded");
            if (!s.expression.empty()) {
                auto condition = evaluate(s.expression);
                if (!condition) return Result<Flow>::failure(condition.error);
                if (!truth(*condition)) return Result<Flow>::success({});
            }
            auto flow = scoped(s.body);
            if (!flow) return flow;
            if (flow->kind == Flow::Kind::returned) return flow;
            if (flow->kind == Flow::Kind::break_loop) return Result<Flow>::success({});
            auto step = sequence(s.step);
            if (!step || step->kind != Flow::Kind::normal) return step;
        }
    }
    Result<Flow> execute_do(const ReplStatement& s) {
        for (;;) {
            auto flow = scoped(s.body);
            if (!flow) return flow;
            if (flow->kind == Flow::Kind::returned) return flow;
            if (flow->kind == Flow::Kind::break_loop) return Result<Flow>::success({});
            if (!consume_statement()) return failure<Flow>(ErrorCode::limit, "statement budget exceeded");
            auto condition = evaluate(s.expression);
            if (!condition) return Result<Flow>::failure(condition.error);
            if (!truth(*condition)) return Result<Flow>::success({});
        }
    }
    Result<Flow> statement(const ReplStatement& s) {
        if (!consume_statement()) return failure<Flow>(ErrorCode::limit, "statement budget exceeded");
        using Kind = ReplStatement::Kind;
        if (s.kind == Kind::block) return scoped(s.body);
        if (s.kind == Kind::conditional) {
            auto condition = evaluate(s.expression);
            if (!condition) return Result<Flow>::failure(condition.error);
            return scoped(truth(*condition) ? s.body : s.otherwise);
        }
        if (s.kind == Kind::while_loop) return execute_while(s);
        if (s.kind == Kind::for_loop) return execute_for(s);
        if (s.kind == Kind::do_loop) return execute_do(s);
        if (s.kind == Kind::switch_statement) return execute_switch(s);
        if (s.kind == Kind::case_label || s.kind == Kind::default_label) return Result<Flow>::success({});
        if (s.kind == Kind::break_loop) return Result<Flow>::success({Flow::Kind::break_loop, {}});
        if (s.kind == Kind::continue_loop) return Result<Flow>::success({Flow::Kind::continue_loop, {}});
        if (s.kind == Kind::return_value) {
            auto value = evaluate(s.expression);
            if (!value) return Result<Flow>::failure(value.error);
            return Result<Flow>::success({Flow::Kind::returned, *value});
        }
        if (s.kind == Kind::declaration) {
            return declare(s);
        } else if (s.kind == Kind::assignment) {
            auto local = find(s.name);
            if (!local) return failure<Flow>(ErrorCode::missing_symbol, "unknown local: " + s.name);
            if(!s.array_index.empty()) return update_array(*local,s);
            if(local->array) return failure<Flow>(ErrorCode::type,"local array requires a subscript: "+s.name);
            if (local->read_only) return failure<Flow>(ErrorCode::type, "cannot update read-only local: " + s.name);
            if (s.increment && local->cell->type == K::I1) return failure<Flow>(ErrorCode::type, "increment of bool is unsupported");
            auto value = evaluate(s.expression);
            if (!value) return Result<Flow>::failure(value.error);
            auto converted = convert_repl_value(*value, local->cell->type);
            if (!converted) return Result<Flow>::failure(converted.error);
            local->cell->value = *converted;
        } else if (s.kind == Kind::expression) {
            auto value = evaluate(s.expression);
            if (!value) return Result<Flow>::failure(value.error);
        } else return failure<Flow>(ErrorCode::unsupported, "unsupported statement");
        return Result<Flow>::success({});
    }
public:
    FunctionExecutor(const Lookup& globals, const Invoke& invoke, const ArrayLookup& subscript, ReplExecutionBudget& budget)
        : globals_(globals), invoke_(invoke), subscript_(subscript), budget_(budget) { scopes_.emplace_back(); }
    Result<Scalar> run(const ReplFunction& fn, const std::vector<Scalar>& args) {
        if (args.size() > fn.parameters.size()) return failure<Scalar>(ErrorCode::type, "argument count mismatch: " + fn.name);
        for (std::size_t i = 0; i < fn.parameters.size(); ++i) {
            const auto& param = fn.parameters[i];
            if (i >= args.size() && !param.default_value)
                return failure<Scalar>(ErrorCode::type, "argument count mismatch: " + fn.name);
            auto converted = convert_repl_value(i < args.size() ? args[i] : *param.default_value, param.type);
            if (!converted) return converted;
            auto cell = std::make_shared<LocalCell>(LocalCell{param.type, *converted});
            if (!scopes_.back().emplace(param.name, Local{std::move(cell), false}).second)
                return failure<Scalar>(ErrorCode::type, "duplicate parameter: " + param.name);
        }
        auto flow = sequence(fn.body);
        if (!flow) return Result<Scalar>::failure(flow.error);
        if (flow->kind == Flow::Kind::normal)
            return failure<Scalar>(ErrorCode::uninitialized, "function reached end without return: " + fn.name);
        if (flow->kind != Flow::Kind::returned)
            return failure<Scalar>(ErrorCode::syntax, "control statement outside loop or switch");
        return convert_repl_value(flow->value, fn.result);
    }
};
} // namespace

Result<std::vector<ReplStatement>> parse_repl_body(const std::vector<Token>& tokens, std::size_t& cursor,
                                                 const ReplTypeAliases* aliases) {
    auto p = cursor;
    try {
        BodyParser parser(tokens, p, aliases);
        auto body = parser.block(0);
        cursor = p;
        return Result<std::vector<ReplStatement>>::success(std::move(body));
    } catch (const ParseError& e) {
        return Result<std::vector<ReplStatement>>::failure(e.error);
    }
}

Result<Scalar> execute_repl_function(const ReplFunction& fn, const std::vector<Scalar>& arguments,
                                     const Lookup& globals, const Invoke& invoke, const ArrayLookup& subscript,
                                     ReplExecutionBudget& budget) {
    FunctionExecutor executor(globals, invoke, subscript, budget);
    return executor.run(fn, arguments);
}

} // namespace cxc::interpret

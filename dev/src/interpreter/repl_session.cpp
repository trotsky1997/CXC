// SPDX-License-Identifier: Apache-2.0
#include "repl.hpp"
#include "cli_support.hpp"

#include <set>
#include <utility>
#include <variant>

namespace cxc::interpret {

// Execute a function with isolated lexical scopes.
Result<Scalar> execute_repl_function(const ReplFunction& fn, const std::vector<Scalar>& arguments,
                                     const Lookup& globals, const Invoke& invoke, const ArrayLookup& subscript,
                                     ReplExecutionBudget& budget);

namespace {
template<class T>
Result<T> failure(ErrorCode code, std::string message) {
    return Result<T>::failure(code, std::move(message));
}
bool at(const std::vector<Token>& t, std::size_t p, std::string_view s) {
    return p < t.size() && t[p].text == s;
}
std::vector<Token> slice(const std::vector<Token>& t, std::size_t first, std::size_t last) {
    return {t.begin() + static_cast<std::ptrdiff_t>(first), t.begin() + static_cast<std::ptrdiff_t>(last)};
}
using SessionValue=std::variant<Scalar,ReplText>;

std::size_t closing_bracket(const std::vector<Token>& tokens, std::size_t opening, std::size_t last) {
    unsigned depth=0;
    for(std::size_t p=opening;p<last;++p) {
        if(at(tokens,p,"[")) ++depth;
        else if(at(tokens,p,"]") && --depth==0) return p;
    }
    return last;
}

Result<Scalar> lookup_array_element(const ReplArrays& arrays, const std::string& name, Scalar index) {
    const auto it=arrays.find(name);
    if(it==arrays.end())
        return failure<Scalar>(ErrorCode::missing_symbol,"unknown array: "+name);
    return read_repl_array(it->second,index);
}

bool declaration_name(const Token& token,const ReplTypeAliases& aliases) {
    if(token.kind!=TokenKind::identifier || aliases.count(token.text)) return false;
    static const std::set<std::string,std::less<>> reserved={
        "bool","char","short","int","long","signed","unsigned","float","double","void",
        "const","constexpr","static_assert","auto","if","else","return","while","for","do","switch","case","break",
        "continue","goto","true","false","using","string","std","typedef","static"
    };
    return !reserved.count(token.text);
}

std::string location(const Token& token) {
    return " at byte "+std::to_string(token.offset);
}

// Validate the entire expression before evaluation, including short-circuited
// branches. The scalar evaluator supplies arithmetic and conversion semantics.
Result<Scalar> constant_expression(const std::vector<Token>& tokens,
                                   const std::map<std::string,ReplVariable>& variables,
                                   const ReplTexts& texts) {
    if(tokens.empty()) return failure<Scalar>(ErrorCode::syntax,"expected constant expression");
    for(std::size_t i=0;i<tokens.size();++i) {
        const auto& token=tokens[i];
        if(token.kind==TokenKind::string_literal)
            return failure<Scalar>(ErrorCode::type,"text is not a scalar constant"+location(token));
        if(token.kind==TokenKind::identifier) {
            if(at(tokens,i+1,"("))
                return failure<Scalar>(ErrorCode::type,"function calls are not supported in constant expressions"+location(token));
            if(token.text=="true" || token.text=="false") continue;
            auto found=variables.find(token.text);
            if(found==variables.end()) {
                if(texts.count(token.text))
                    return failure<Scalar>(ErrorCode::type,"text is not a scalar constant"+location(token));
                return failure<Scalar>(ErrorCode::missing_symbol,"unknown constant: "+token.text+location(token));
            }
            if(!found->second.constant_expression)
                return failure<Scalar>(ErrorCode::type,"variable is not a constant expression: "+token.text+location(token));
        }
        if(repl_increment(token.text) || repl_assignment_operator(token.text))
            return failure<Scalar>(ErrorCode::type,"updates are not allowed in constant expressions"+location(token));
    }
    Lookup lookup=[&variables](const std::string& name)->Result<Scalar> {
        auto found=variables.find(name);
        if(found==variables.end() || !found->second.constant_expression)
            return failure<Scalar>(ErrorCode::type,"not a constant expression: "+name);
        return Result<Scalar>::success(found->second.value);
    };
    Invoke invoke=[](const std::string& name,const std::vector<Scalar>&)->Result<Scalar> {
        return failure<Scalar>(ErrorCode::type,"function calls are not supported in constant expressions: "+name);
    };
    return evaluate_expression(tokens,0,tokens.size(),lookup,invoke);
}

Result<SubmitResult> evaluate_static_assert(const std::vector<Token>& t,std::size_t end,
                                           const std::map<std::string,ReplVariable>& variables,
                                           const ReplTexts& texts) {
    auto syntax=[&](std::size_t p,std::string message) {
        if(p<t.size()) message+=location(t[p]);
        return failure<SubmitResult>(ErrorCode::syntax,std::move(message));
    };
    if(!at(t,1,"(")) return syntax(1,"expected '(' after static_assert");
    std::size_t p=2, comma=end, close=end;
    unsigned depth=0;
    for(;p<end;++p) {
        if(t[p].text=="(") ++depth;
        else if(t[p].text==")") {
            if(!depth) { close=p; break; }
            --depth;
        } else if(t[p].text=="," && !depth) { comma=p; }
    }
    if(close==end) return syntax(p,"expected ')' after static_assert");
    if(close+2!=end || !at(t,close+1,";")) return syntax(close+1,"expected ';' after static_assert");
    if(comma!=end && (comma+2!=close || t[comma+1].kind!=TokenKind::string_literal ||
                      t[comma+1].text.empty() || t[comma+1].text.front()!='"'))
        return syntax(comma+1,"expected ordinary string literal as static_assert message");
    if(comma!=end) {
        auto message=ReplText::from_literal(t[comma+1].text);
        if(!message) return Result<SubmitResult>::failure(message.error);
    }
    const auto last=comma==end?close:comma;
    if(last==2) return syntax(2,"expected static_assert condition");
    auto value=constant_expression(slice(t,2,last),variables,texts);
    if(!value) {
        if(value.error.code==ErrorCode::missing_symbol)
            return failure<SubmitResult>(ErrorCode::type,
                "static_assert condition is not a constant expression"+location(t[0])+": "+value.error.message);
        return Result<SubmitResult>::failure(value.error);
    }
    const bool truth=value->kind==K::F32 || value->kind==K::F64
        ? float_value(*value)!=0.0 : signed_value(*value)!=0;
    if(!truth) {
        std::string message="static assertion failed";
        if(comma!=end) message+=" "+t[comma+1].text;
        return failure<SubmitResult>(ErrorCode::type,message+location(t[0]));
    }
    return Result<SubmitResult>::success({false,{},"static_assert passed",{}});
}

// Scalar indices share the ordinary bounded Lookup and Invoke callbacks.
class TextExpression {
    const std::vector<Token>& tokens_;
    const ReplTexts& texts_;
    const Lookup& lookup_;
    const Invoke& invoke_;
    const ArrayLookup& subscript_;
    const ReplScriptArguments* arguments_;
    std::size_t pos_,end_;
    bool evaluating_;
    bool eat(std::string_view text) {
        if(pos_<end_ && tokens_[pos_].text==text) { ++pos_; return true; }
        return false;
    }
    Result<SessionValue> fail(std::string message) const {
        if(pos_<end_) message+=" at byte "+std::to_string(tokens_[pos_].offset);
        return failure<SessionValue>(ErrorCode::syntax,std::move(message));
    }
    Result<SessionValue> atom(unsigned depth) {
        if(depth>128) return failure<SessionValue>(ErrorCode::limit,"text expression depth exceeded");
        if(pos_>=end_) return fail("expected text expression");
        Result<SessionValue> value=fail("expected text literal or variable");
        if(eat("(")) {
            value=expression(depth+1);
            if(!value) return value;
            if(!eat(")")) return fail("expected ')' in text expression");
        } else if(tokens_[pos_].kind==TokenKind::string_literal) {
            auto text=evaluating_?ReplText::from_literal(tokens_[pos_].text):
                Result<ReplText>::success(ReplText{});
            ++pos_;
            if(!text) return Result<SessionValue>::failure(text.error);
            while(pos_<end_ && tokens_[pos_].kind==TokenKind::string_literal) {
                auto next=evaluating_?ReplText::from_literal(tokens_[pos_].text):
                    Result<ReplText>::success(ReplText{});
                ++pos_;
                if(!next) return Result<SessionValue>::failure(next.error);
                auto joined=text->concat(*next);
                if(!joined) return Result<SessionValue>::failure(joined.error);
                text=std::move(joined);
            }
            value=Result<SessionValue>::success(SessionValue{std::move(*text)});
        } else {
            const auto& token=tokens_[pos_++];
            if(arguments_ && token.text=="argv") {
                if(!eat("[")) return fail("argv requires an index");
                const auto first=pos_;
                const auto last=closing_bracket(tokens_,first-1,end_);
                if(last==end_||last==first) return fail("expected nonempty argv index and ']'");
                pos_=last+1;
                if(!evaluating_)value=Result<SessionValue>::success(SessionValue{ReplText{}});
                else {
                    auto index=evaluate_expression(tokens_,first,last,lookup_,invoke_,subscript_);
                    if(!index)return Result<SessionValue>::failure(index.error);
                    if(!integer_kind(index->kind))return failure<SessionValue>(ErrorCode::type,"argv index must be an integer");
                    const auto offset=index->kind==K::I1?std::int64_t(truth(*index)):signed_value(*index);
                    if(offset<0)return failure<SessionValue>(ErrorCode::bounds,"argv index out of range");
                    auto argument=arguments_->get(static_cast<std::size_t>(offset));
                    if(!argument)return Result<SessionValue>::failure(argument.error);
                    value=Result<SessionValue>::success(SessionValue{std::move(*argument)});
                }
            } else {
                const auto found=texts_.find(token.text);
                if(found==texts_.end())
                    return failure<SessionValue>(ErrorCode::missing_symbol,"unknown text: "+token.text);
                value=Result<SessionValue>::success(SessionValue{evaluating_?found->second:ReplText{}});
            }
        }
        while(pos_<end_) {
            auto text=std::get_if<ReplText>(&*value);
            if(!text) break;
            if(eat(".")) {
                if(!eat("size") || !eat("(") || !eat(")")) return fail("expected .size()");
                auto size=make_integer(K::I64,evaluating_?text->size():0);
                if(!size) return Result<SessionValue>::failure(size.error);
                value=Result<SessionValue>::success(SessionValue{*size});
            } else if(eat("[")) {
                const auto first=pos_;
                unsigned nested=0;
                while(pos_<end_) {
                    if(tokens_[pos_].text=="]") {
                        if(!nested) break;
                        --nested;
                    } else if(tokens_[pos_].text=="[") ++nested;
                    ++pos_;
                }
                const auto last=pos_;
                if(!eat("]")) return fail("expected ']' after index");
                if(first==last) return fail("empty text index");
                if(!evaluating_) {
                    auto number=make_integer(K::I32,0);
                    value=Result<SessionValue>::success(SessionValue{*number});
                    continue;
                }
                auto index=evaluate_expression(tokens_,first,last,lookup_,invoke_,subscript_);
                if(!index) return Result<SessionValue>::failure(index.error);
                if(!integer_kind(index->kind))
                    return failure<SessionValue>(ErrorCode::type,"text index requires an integer");
                const auto offset=signed_value(*index);
                if(offset<0 || static_cast<std::uint64_t>(offset)>=text->size())
                    return failure<SessionValue>(ErrorCode::bounds,"text byte index out of range");
                auto byte=text->at(static_cast<std::size_t>(offset));
                if(!byte) return Result<SessionValue>::failure(byte.error);
                auto number=make_integer(K::I32,*byte);
                if(!number) return Result<SessionValue>::failure(number.error);
                value=Result<SessionValue>::success(SessionValue{*number});
            } else break;
        }
        return value;
    }
    Result<SessionValue> expression(unsigned depth) {
        auto left=atom(depth);
        if(!left) return left;
        while(std::holds_alternative<ReplText>(*left) && eat("+")) {
            auto right=atom(depth+1);
            if(!right) return right;
            auto a=std::get_if<ReplText>(&*left), b=std::get_if<ReplText>(&*right);
            if(!a || !b) return failure<SessionValue>(ErrorCode::type,"concatenation requires two texts");
            auto joined=a->concat(*b);
            if(!joined) return Result<SessionValue>::failure(joined.error);
            left=Result<SessionValue>::success(SessionValue{std::move(*joined)});
        }
        return left;
    }
public:
    TextExpression(const std::vector<Token>& tokens,const ReplTexts& texts,
                   const Lookup& lookup,const Invoke& invoke,const ArrayLookup& subscript,
                   const ReplScriptArguments* arguments,std::size_t first,std::size_t last,bool evaluating=true)
        :tokens_(tokens),texts_(texts),lookup_(lookup),invoke_(invoke),subscript_(subscript),arguments_(arguments),pos_(first),end_(last),
         evaluating_(evaluating) {}
    Result<SessionValue> prefix() { return expression(0); }
    std::size_t position() const noexcept { return pos_; }
};

bool text_parenthesis(const std::vector<Token>& tokens,std::size_t first,const ReplTexts& texts) {
    if(tokens[first].text!="(") return false;
    unsigned depth=0;
    std::size_t closing=first;
    for(;closing<tokens.size();++closing) {
        if(tokens[closing].text=="(") ++depth;
        else if(tokens[closing].text==")" && --depth==0) break;
    }
    if(closing>=tokens.size()) return false;
    if(closing+1<tokens.size() && (tokens[closing+1].text=="." || tokens[closing+1].text=="["))
        return true;
    bool contains_text=false;
    for(auto p=first+1;p<closing;++p) {
        if(tokens[p].kind==TokenKind::string_literal || texts.count(tokens[p].text)) contains_text=true;
        else if(tokens[p].text!="(" && tokens[p].text!=")" && tokens[p].text!="+") return false;
    }
    return contains_text;
}

Result<SessionValue> evaluate_session_value(const std::vector<Token>& tokens,const ReplTexts& texts,
                                           const Lookup& lookup,const Invoke& invoke,const ArrayLookup& subscript,
                                           const ReplScriptArguments* arguments) {
    std::vector<Token> scalar_tokens;
    std::map<std::string,std::function<Result<Scalar>()>> scalar_atoms;
    for(std::size_t p=0;p<tokens.size();) {
        if(tokens[p].kind!=TokenKind::string_literal && !texts.count(tokens[p].text) && !(arguments && tokens[p].text=="argv") &&
           !text_parenthesis(tokens,p,texts)) {
            scalar_tokens.push_back(tokens[p++]); continue;
        }
        TextExpression parser(tokens,texts,lookup,invoke,subscript,arguments,p,tokens.size(),false);
        auto value=parser.prefix();
        if(!value) return value;
        if(std::holds_alternative<ReplText>(*value)) {
            if(p==0 && parser.position()==tokens.size()) {
                TextExpression expression(tokens,texts,lookup,invoke,subscript,arguments,0,tokens.size());
                return expression.prefix();
            }
            return failure<SessionValue>(ErrorCode::type,"text requires concatenation, .size(), or a byte index");
        }
        const std::string name=std::string(1,'\x1f')+"text"+std::to_string(scalar_atoms.size());
        const auto first=p,last=parser.position();
        scalar_atoms.emplace(name,[&,first,last,cached=std::optional<Result<Scalar>>{}]() mutable -> Result<Scalar> {
            if(cached) return *cached;
            TextExpression expression(tokens,texts,lookup,invoke,subscript,arguments,first,last);
            auto value=expression.prefix();
            if(!value) cached=Result<Scalar>::failure(value.error);
            else if(auto scalar=std::get_if<Scalar>(&*value)) cached=Result<Scalar>::success(*scalar);
            else cached=failure<Scalar>(ErrorCode::type,"text primary requires a scalar postfix");
            return *cached;
        });
        scalar_tokens.push_back({TokenKind::identifier,name,tokens[p].offset});
        p=parser.position();
    }
    Lookup values=[&](const std::string& name) -> Result<Scalar> {
        const auto found=scalar_atoms.find(name);
        if(found!=scalar_atoms.end()) return found->second();
        return lookup(name);
    };
    auto scalar=evaluate_expression(scalar_tokens,0,scalar_tokens.size(),values,invoke,subscript);
    if(!scalar) return Result<SessionValue>::failure(scalar.error);
    return Result<SessionValue>::success(SessionValue{*scalar});
}
}

Result<Scalar> Session::evaluate(const std::vector<Token>& tokens, ReplExecutionBudget& budget) {
    Lookup lookup = [this](const std::string& name) -> Result<Scalar> {
        auto it = variables_.find(name);
        if (it == variables_.end()) return failure<Scalar>(ErrorCode::missing_symbol, "unknown variable: " + name);
        return Result<Scalar>::success(it->second.value);
    };
    Invoke call = [this, &budget](const std::string& name, const std::vector<Scalar>& args) {
        return invoke(name, args, budget);
    };
    ArrayLookup subscript=[this](const std::string& name,Scalar index) {
        return lookup_array_element(arrays_,name,index);
    };
    auto value=evaluate_session_value(tokens,texts_,lookup,call,subscript,script_arguments_?&*script_arguments_:nullptr);
    if(!value) return Result<Scalar>::failure(value.error);
    if(auto scalar=std::get_if<Scalar>(&*value)) return Result<Scalar>::success(*scalar);
    return failure<Scalar>(ErrorCode::type,"scalar expression cannot produce text");
}

Result<Scalar> Session::invoke(const std::string& name, const std::vector<Scalar>& arguments,
                                ReplExecutionBudget& budget) {
    auto it = functions_.find(name);
    if (it == functions_.end()) return failure<Scalar>(ErrorCode::missing_symbol, "unknown function: " + name);
    if (budget.depth >= 64 || budget.calls == 0)
        return failure<Scalar>(ErrorCode::limit, "function call budget or depth exceeded");
    --budget.calls;
    ++budget.depth;
    struct DepthGuard {
        unsigned& depth;
        ~DepthGuard() { --depth; }
    } guard{budget.depth};
    Lookup globals = [this](const std::string& key) -> Result<Scalar> {
        auto found = variables_.find(key);
        if (found == variables_.end()) return failure<Scalar>(ErrorCode::missing_symbol, "unknown variable: " + key);
        return Result<Scalar>::success(found->second.value);
    };
    Invoke call = [this, &budget](const std::string& key, const std::vector<Scalar>& args) {
        return invoke(key, args, budget);
    };
    ArrayLookup subscript=[this](const std::string& key,Scalar index) {
        return lookup_array_element(arrays_,key,index);
    };
    return execute_repl_function(it->second, arguments, globals, call, subscript, budget);
}

Result<bool> check_repl_static_assert(const std::vector<Token>& tokens) {
    return check_repl_static_assert(tokens, {});
}

Result<bool> check_repl_static_assert(const std::vector<Token>& tokens,
                                      const ReplConstantValues& constants) {
    std::map<std::string, ReplVariable> variables;
    for (const auto& [name, value] : constants) {
        ReplVariable variable;
        variable.type = value.kind;
        variable.value = value;
        variable.read_only = true;
        variable.constant_expression = true;
        variables.emplace(name, std::move(variable));
    }
    auto result = evaluate_static_assert(tokens, tokens.size(), variables, {});
    if (!result) return Result<bool>::failure(result.error);
    return Result<bool>::success(true);
}

Result<SubmitResult> Session::submit(std::string_view source) {
    // Assertions leave the entire session, including history, unchanged.
    auto tokens=lex_repl(source);
    if(tokens && at(*tokens,0,"static_assert")) return submit_impl(source);
    auto result=submit_impl(source);
    if(result) {
        const auto shown=result->text?result->text->display():
            result->has_value?cli::render(result->value):result->message;
        (void)history_.append(source,shown);
    } else (void)history_.append(source,std::nullopt,result.error.code);
    return result;
}

Result<SubmitResult> Session::submit_impl(std::string_view source) {
    auto lexed = lex_repl(source);
    if (!lexed) return Result<SubmitResult>::failure(lexed.error);
    const auto& t = *lexed;
    const std::size_t end = t.empty() ? 0 : t.size() - 1;
    if (!end) return Result<SubmitResult>::success({});
    if(at(t,0,"static_assert")) return evaluate_static_assert(t,end,variables_,texts_);
    std::size_t p = 0;
    if(at(t,0,"using")) {
        if (end<5 || !declaration_name(t[1],aliases_) || !at(t,2,"=") || !at(t,end-1,";"))
            return failure<SubmitResult>(ErrorCode::syntax,"expected 'using Name = scalar-type;'");
        const auto& name=t[1].text;
        if(variables_.count(name) || texts_.count(name) || functions_.count(name) || (arrays_.count(name)||(script_arguments_&&name=="argv")))
            return failure<SubmitResult>(ErrorCode::type,"name is already declared: "+name);
        std::size_t target=3;
        auto resolved=parse_repl_type(t,target,&aliases_);
        if(!resolved) return Result<SubmitResult>::failure(resolved.error);
        if(target!=end-1) return failure<SubmitResult>(ErrorCode::unsupported,"alias requires one supported scalar type");
        aliases_.emplace(name,*resolved);
        return Result<SubmitResult>::success({false,{},"type alias declared: "+name,{}});
    }
    const bool explicit_text=at(t,0,"string") || (at(t,0,"std") && at(t,1,"::") && at(t,2,"string"));
    const bool constexpr_decl=at(t,0,"constexpr");
    bool read_only=constexpr_decl || at(t,0,"const");
    if(read_only) ++p;
    const auto type_start=p;
    const bool automatic=at(t,p,"auto");
    if(automatic) ++p;
    Result<K> type=automatic?Result<K>::success(K::I32):parse_repl_type(t,p,&aliases_);
    if(type && at(t,p,"const")) {
        if(read_only) return failure<SubmitResult>(ErrorCode::syntax,"duplicate const"+location(t[p]));
        read_only=true;
        ++p;
    }
    ReplExecutionBudget budget;
    Lookup lookup=[this](const std::string& name)->Result<Scalar> {
        const auto found=variables_.find(name);
        if(found==variables_.end()) return failure<Scalar>(ErrorCode::missing_symbol,"unknown variable: "+name);
        return Result<Scalar>::success(found->second.value);
    };
    Invoke call=[this,&budget](const std::string& name,const std::vector<Scalar>& args) {
        return invoke(name,args,budget);
    };
    ArrayLookup subscript=[this](const std::string& key,Scalar index) {
        return lookup_array_element(arrays_,key,index);
    };
    auto value_expression=[&](std::size_t first,std::size_t last) {
        return evaluate_session_value(slice(t,first,last),texts_,lookup,call,subscript,script_arguments_?&*script_arguments_:nullptr);
    };
    if(type && p<end && declaration_name(t[p],aliases_) && at(t,p+1,"[")) {
        const auto name=t[p].text;
        if(automatic || constexpr_decl)
            return failure<SubmitResult>(ErrorCode::unsupported,"array requires an explicit scalar element type");
        if(variables_.count(name)||texts_.count(name)||functions_.count(name)||(arrays_.count(name)||(script_arguments_&&name=="argv")))
            return failure<SubmitResult>(ErrorCode::type,"name is already declared: "+name);
        if(!at(t,end-1,";"))
            return failure<SubmitResult>(ErrorCode::syntax,"expected ';' after array declaration");
        const auto close=closing_bracket(t,p+1,end-1);
        if(close==end-1 || close==p+2)
            return failure<SubmitResult>(ErrorCode::syntax,"expected fixed array extent and ']'");
        auto extent=constant_expression(slice(t,p+2,close),variables_,texts_);
        if(!extent) return Result<SubmitResult>::failure(extent.error);
        if(!integer_kind(extent->kind))
            return failure<SubmitResult>(ErrorCode::type,"array extent must be an integer constant");
        const auto count=extent->kind==K::I1 ? std::int64_t(truth(*extent)) : signed_value(*extent);
        if(count<=0 || static_cast<std::uint64_t>(count)>repl_array_max_elements)
            return failure<SubmitResult>(ErrorCode::limit,"fixed array extent is out of range");
        std::size_t initializer=close+1;
        const bool has_initializer=initializer!=end-1;
        if(read_only && !has_initializer)
            return failure<SubmitResult>(ErrorCode::type,"const array requires an initializer");
        std::vector<Scalar> values;
        if(has_initializer) {
            if(at(t,initializer,"=")) ++initializer;
            if(!at(t,initializer,"{") || !at(t,end-2,"}"))
                return failure<SubmitResult>(ErrorCode::unsupported,"array requires braced initialization");
            const auto last=end-2;
            if(initializer>=last)
                return failure<SubmitResult>(ErrorCode::syntax,"invalid array initializer");
            std::size_t first=initializer+1;
            unsigned nested=0;
            for(std::size_t i=first;i<=last;++i) {
                if(i==last || (!nested && at(t,i,","))) {
                    if(first==i) {
                        if(i!=last) return failure<SubmitResult>(ErrorCode::syntax,"empty array initializer element");
                    } else {
                        if(values.size()>=static_cast<std::size_t>(count))
                            return failure<SubmitResult>(ErrorCode::bounds,"too many array initializers");
                        auto value=evaluate(slice(t,first,i),budget);
                        if(!value) return Result<SubmitResult>::failure(value.error);
                        values.push_back(*value);
                    }
                    first=i+1;
                } else if(at(t,i,"(")||at(t,i,"[")) ++nested;
                else if(at(t,i,")")||at(t,i,"]")) {
                    if(!nested) return failure<SubmitResult>(ErrorCode::syntax,"unbalanced array initializer");
                    --nested;
                } else if(at(t,i,"{")||at(t,i,"}"))
                    return failure<SubmitResult>(ErrorCode::unsupported,"nested array initializer is unsupported");
            }
            if(nested) return failure<SubmitResult>(ErrorCode::syntax,"unbalanced array initializer");
        }
        auto array=make_repl_array(*type,static_cast<std::size_t>(count),read_only,has_initializer,values);
        if(!array) return Result<SubmitResult>::failure(array.error);
        arrays_.emplace(name,std::move(*array));
        return Result<SubmitResult>::success({false,{},"array declared: "+name,{}});
    }
    if(type && at(t,p,"&")) {
        if(constexpr_decl)
            return failure<SubmitResult>(ErrorCode::type,"constexpr references are unsupported");
        ++p;
        if(p>=end || !declaration_name(t[p],aliases_))
            return failure<SubmitResult>(ErrorCode::syntax,"expected reference name"+(p<t.size()?location(t[p]):std::string{}));
        const auto name=t[p++].text;
        if(variables_.count(name) || texts_.count(name) || functions_.count(name) || (arrays_.count(name)||(script_arguments_&&name=="argv")))
            return failure<SubmitResult>(ErrorCode::type,"name is already declared: "+name);
        if(!at(t,end-1,";")) return failure<SubmitResult>(ErrorCode::syntax,"expected ';' after declaration");
        if(p>=end-1 || !at(t,p,"=") || p+1>=end-1)
            return failure<SubmitResult>(ErrorCode::type,"reference requires an initializer: "+name);
        if(p+2!=end-1 || t[p+1].kind!=TokenKind::identifier ||
           t[p+1].text=="true" || t[p+1].text=="false")
            return failure<SubmitResult>(ErrorCode::type,"reference requires a named scalar lvalue: "+name);
        const auto& target=t[p+1].text;
        if(target==name) return failure<SubmitResult>(ErrorCode::type,"cannot bind reference to itself: "+name);
        const auto found=variables_.find(target);
        if(found==variables_.end()) {
            if(texts_.count(target) || functions_.count(target) || arrays_.count(target))
                return failure<SubmitResult>(ErrorCode::type,"reference requires a scalar variable: "+target);
            return failure<SubmitResult>(ErrorCode::missing_symbol,"unknown variable: "+target);
        }
        const auto& binding=found->second;
        if(!read_only && binding.read_only)
            return failure<SubmitResult>(ErrorCode::type,"cannot bind mutable reference to read-only variable: "+target);
        if(!automatic && *type!=binding.type)
            return failure<SubmitResult>(ErrorCode::type,"reference type does not match target: "+target);
        const auto owner=binding.reference_target.value_or(target);
        variables_.emplace(name,ReplVariable{binding.type,binding.value,read_only,false,owner});
        return Result<SubmitResult>::success({false,{},"variable declared: "+name,{}});
    }
    auto scalar_initializer = [&](std::size_t start) -> Result<Scalar> {
        const bool copy = at(t, start, "=");
        if (copy) ++start;
        const bool braced = at(t, start, "{");
        std::size_t stop = end - 1;
        if (braced) {
            if (automatic) return failure<Scalar>(ErrorCode::type, "scalar list requires an explicit type");
            if (start + 1 >= stop || !at(t, stop - 1, "}"))
                return failure<Scalar>(ErrorCode::syntax, "expected closing brace in scalar initializer");
            ++start;
            --stop;
            if (start == stop) return convert_repl_value(Scalar{K::I32, 0}, *type);
        } else if (!copy || start >= stop) {
            return failure<Scalar>(ErrorCode::type, "scalar declaration requires an initializer");
        }
        const auto expression = slice(t, start, stop);
        auto value = constexpr_decl ? constant_expression(expression, variables_, texts_)
                                    : evaluate(expression, budget);
        if (!value || automatic) return value;
        return braced ? convert_repl_list_element(*value, *type) : convert_repl_value(*value, *type);
    };
    if(read_only) {
        if(!type) return failure<SubmitResult>(ErrorCode::type,"expected supported scalar type"+location(t[type_start]));
        if(p>=end || !declaration_name(t[p],aliases_))
            return failure<SubmitResult>(ErrorCode::syntax,"expected declaration name"+(p<t.size()?location(t[p]):std::string{}));
        const auto name=t[p++].text;
        if(variables_.count(name) || texts_.count(name) || functions_.count(name) || (arrays_.count(name)||(script_arguments_&&name=="argv")))
            return failure<SubmitResult>(ErrorCode::type,"name is already declared: "+name);
        if(!at(t,end-1,";")) return failure<SubmitResult>(ErrorCode::syntax,"expected ';' after declaration");
        auto converted=scalar_initializer(p);
        if(!converted) return Result<SubmitResult>::failure(converted.error);
        variables_.emplace(name,ReplVariable{converted->kind,*converted,true,constexpr_decl});
        return Result<SubmitResult>::success({false,{},"variable declared: "+name,{}});
    }
    if(explicit_text || automatic) {
        p=explicit_text && at(t,0,"std")?3:1;
        if(p>=end || !declaration_name(t[p],aliases_))
            return failure<SubmitResult>(ErrorCode::syntax,"expected declaration name");
        const std::string name=t[p++].text;
        if(variables_.count(name) || texts_.count(name) || functions_.count(name) || (arrays_.count(name)||(script_arguments_&&name=="argv")))
            return failure<SubmitResult>(ErrorCode::type,"name is already declared: "+name);
        if(!at(t,end-1,";")) return failure<SubmitResult>(ErrorCode::syntax,"expected ';' after declaration");
        Result<SessionValue> value=Result<SessionValue>::success(SessionValue{ReplText{}});
        if(p==end-1) {
            if(automatic) return failure<SubmitResult>(ErrorCode::syntax,"auto requires an initializer");
        } else {
            if(!at(t,p,"=")) return failure<SubmitResult>(ErrorCode::unsupported,"unsupported text/auto declaration");
            value=value_expression(p+1,end-1);
        }
        if(!value) return Result<SubmitResult>::failure(value.error);
        if(auto text=std::get_if<ReplText>(&*value)) texts_.emplace(name,std::move(*text));
        else {
            if(explicit_text) return failure<SubmitResult>(ErrorCode::type,"text initializer required");
            const auto scalar=std::get<Scalar>(*value);
            variables_.emplace(name,ReplVariable{scalar.kind,scalar});
        }
        return Result<SubmitResult>::success({false,{},"variable declared: "+name,{}});
    }
    if(type) {
        if (p >= end || !declaration_name(t[p],aliases_))
            return failure<SubmitResult>(ErrorCode::syntax, "expected declaration name");
        const std::string name = t[p++].text;
        if (at(t, p, "(")) {
            auto fn = parse_repl_function(t,&aliases_);
            if (!fn) return Result<SubmitResult>::failure(fn.error);
            if (variables_.count(name) || texts_.count(name) || (arrays_.count(name)||(script_arguments_&&name=="argv"))) return failure<SubmitResult>(ErrorCode::type, "name belongs to a variable: " + name);
            fn->declaration_source=std::string(source);
            functions_.insert_or_assign(name, std::move(*fn));
            return Result<SubmitResult>::success({false,{},"function declared: " + name,{}});
        }
        if (functions_.count(name)) return failure<SubmitResult>(ErrorCode::type, " name belongs to a function: " + name);
        if (variables_.count(name) || texts_.count(name) || (arrays_.count(name)||(script_arguments_&&name=="argv"))) return failure<SubmitResult>(ErrorCode::type, "variable already declared: " + name);
        if (end <= p || !at(t, end - 1, ";"))
            return failure<SubmitResult>(ErrorCode::syntax, "expected ';' after declaration");
        auto converted = p == end - 1 ? convert_repl_value(Scalar{K::I32, 0}, *type)
                                      : scalar_initializer(p);
        if (!converted) return Result<SubmitResult>::failure(converted.error);
        variables_.emplace(name, ReplVariable{*type, *converted});
        return Result<SubmitResult>::success({false,{},"variable declared: "+name,{}});
    }
    std::size_t last = end;
    if (last && at(t, last - 1, ";")) --last;
    const bool prefix_increment=last>0 && repl_increment(t[0].text);
    const std::size_t name_position=prefix_increment?1:0;
    if(name_position+1<last && t[name_position].kind==TokenKind::identifier &&
       arrays_.count(t[name_position].text) && at(t,name_position+1,"[")) {
        const auto close=closing_bracket(t,name_position+1,last);
        const bool postfix_increment=close+2==last && repl_increment(t[close+1].text);
        const bool assignment=close+1<last && repl_assignment_operator(t[close+1].text).has_value();
        if(prefix_increment||postfix_increment||assignment) {
            if(close==last || (prefix_increment && close+1!=last))
                return failure<SubmitResult>(ErrorCode::syntax,"invalid array update");
            auto& array=arrays_.at(t[name_position].text);
            if(array.read_only)
                return failure<SubmitResult>(ErrorCode::type,"array is read-only");
            auto index=evaluate(slice(t,name_position+2,close),budget);
            if(!index) return Result<SubmitResult>::failure(index.error);
            const auto op=prefix_increment?t[0].text:t[close+1].text;
            const bool increment_array=prefix_increment||postfix_increment;
            const auto operation=increment_array?std::string_view(op=="++"?"+":"-"):*repl_assignment_operator(op);
            if(increment_array && array.element_type==K::I1)
                return failure<SubmitResult>(ErrorCode::type,"increment of bool is unsupported");
            std::vector<Token> expression=increment_array?
                std::vector<Token>{{TokenKind::number,"1",t[name_position].offset}}:slice(t,close+2,last);
            Result<Scalar> value;
            if(operation.empty()) value=evaluate(expression,budget);
            else {
                auto before=read_repl_array(array,*index);
                if(!before) return Result<SubmitResult>::failure(before.error);
                const Token stored{TokenKind::identifier,std::string(1,'\x1f')+"array-element",t[name_position].offset};
                expression=repl_update_expression(stored,operation,std::move(expression));
                Lookup update_lookup=[&](const std::string& name)->Result<Scalar> {
                    if(name==stored.text) return before;
                    return lookup(name);
                };
                auto evaluated=evaluate_session_value(expression,texts_,update_lookup,call,subscript,script_arguments_?&*script_arguments_:nullptr);
                if(!evaluated) return Result<SubmitResult>::failure(evaluated.error);
                if(auto scalar=std::get_if<Scalar>(&*evaluated))value=Result<Scalar>::success(*scalar);
                else return failure<SubmitResult>(ErrorCode::type,"array requires scalar assignment");
            }
            if(!value) return Result<SubmitResult>::failure(value.error);
            auto written=write_repl_array(array,*index,*value);
            if(!written) return Result<SubmitResult>::failure(written.error);
            return Result<SubmitResult>::success({});
        }
    }
    std::optional<std::string> update;
    std::vector<Token> rhs;
    bool increment=false;
    std::string_view update_operator;
    if(last==2 && repl_increment(t[0].text) && t[1].kind==TokenKind::identifier) {
        update=t[1].text;
        rhs=repl_increment_expression(t[1],t[0].text);
        increment=true;
        update_operator=t[0].text;
    } else if(last==2 && t[0].kind==TokenKind::identifier && repl_increment(t[1].text)) {
        update=t[0].text;
        rhs=repl_increment_expression(t[0],t[1].text);
        increment=true;
        update_operator=t[1].text;
    } else if(last>=2 && t[0].kind==TokenKind::identifier && repl_assignment_operator(t[1].text)) {
        update=t[0].text;
        rhs=repl_update_expression(t[0],*repl_assignment_operator(t[1].text),slice(t,2,last));
        update_operator=t[1].text;
    }
    if(update) {
        auto text=texts_.find(*update);
        if(text!=texts_.end()) {
            if(update_operator!="=" && update_operator!="+=")
                return failure<SubmitResult>(ErrorCode::unsupported,"text assignment supports '=' and '+='");
            auto value=evaluate_session_value(rhs,texts_,lookup,call,subscript,script_arguments_?&*script_arguments_:nullptr);
            if(!value) return Result<SubmitResult>::failure(value.error);
            auto replacement=std::get_if<ReplText>(&*value);
            if(!replacement) return failure<SubmitResult>(ErrorCode::type,"text assignment requires text");
            text->second=std::move(*replacement);
            return Result<SubmitResult>::success({false,{},"variable assigned: "+*update,{}});
        }
        auto it = variables_.find(*update);
        if (it == variables_.end()) return failure<SubmitResult>(ErrorCode::missing_symbol, "unknown variable: " + *update);
        if(it->second.read_only)
            return failure<SubmitResult>(ErrorCode::type,"cannot modify read-only variable: "+*update+location(t[0]));
        if(increment && it->second.type==K::I1) return failure<SubmitResult>(ErrorCode::type,"increment of bool is unsupported");
        auto value = evaluate(rhs, budget);
        if (!value) return Result<SubmitResult>::failure(value.error);
        auto converted = convert_repl_value(*value, it->second.type);
        if (!converted) return Result<SubmitResult>::failure(converted.error);
        // Resolve by name. Bindings persist until reset and references are
        // flattened at declaration, so no pointer into the map is retained.
        const std::string owner=it->second.reference_target.value_or(*update);
        variables_.at(owner).value=*converted;
        for(auto& entry:variables_) {
            if(entry.second.reference_target && *entry.second.reference_target==owner)
                entry.second.value=*converted;
        }
        return Result<SubmitResult>::success({});
    }
    auto value = value_expression(0,last);
    if (!value) return Result<SubmitResult>::failure(value.error);
    if(auto text=std::get_if<ReplText>(&*value))
        return Result<SubmitResult>::success({true,{},"",std::move(*text)});
    return Result<SubmitResult>::success({true,std::get<Scalar>(*value),{},{}});
}

Result<bool> Session::set_script_arguments(const std::vector<std::string_view>& arguments) {
    if(!script_arguments_ && (variables_.count("argc")||variables_.count("argv")||texts_.count("argc")||texts_.count("argv")||
       functions_.count("argc")||functions_.count("argv")||arrays_.count("argc")||arrays_.count("argv")||aliases_.count("argc")||aliases_.count("argv")))
        return failure<bool>(ErrorCode::type,"script arguments conflict with existing bindings");
    ReplScriptArguments owned;
    auto result=owned.set(arguments);
    if(!result)return result;
    const auto count=make_integer(K::I32,owned.size());
    if(!count)return Result<bool>::failure(count.error);
    script_arguments_=std::move(owned);
    variables_.insert_or_assign("argc",ReplVariable{K::I32,*count,true,false});
    return result;
}

void Session::reset() {
    variables_.clear();
    if(script_arguments_) {
        const auto count=make_integer(K::I32,script_arguments_->size());
        variables_.emplace("argc",ReplVariable{K::I32,*count,true,false});
    }
    functions_.clear();
    texts_.clear();
    arrays_.clear();
    aliases_.clear();
    history_.clear();
}

} // namespace cxc::interpret

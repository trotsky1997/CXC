#include "repl.hpp"
#include "repl_text.hpp"

#include <algorithm>
#include <charconv>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <memory>

namespace cxc { namespace interpret {
namespace {
using K = lowir::TypeKind;
using B = lowir::BinaryOp;
using U = lowir::UnaryOp;
using P = lowir::ComparePredicate;
template<class T> Result<T> error(ErrorCode code, std::string message) {
    return Result<T>::failure(code, std::move(message));
}
Result<Scalar> boolean(bool value) { return make_integer(K::I1, value ? 1 : 0); }

Result<Scalar> literal(const Token& token) {
    if (token.kind == TokenKind::character_literal) {
        const auto character = decode_repl_character_literal(token.text);
        if (!character) return error<Scalar>(character.error.code, character.error.message);
        return make_integer(K::I8, *character);
    }
    auto text = token.text;
    text.erase(std::remove(text.begin(), text.end(), '\''), text.end());
    const bool hex = text.size() >= 2 && (text.substr(0,2) == "0x" || text.substr(0,2) == "0X");
    const bool binary = text.size() >= 2 && (text.substr(0, 2) == "0b" || text.substr(0, 2) == "0B");
    const bool floating = text.find('.') != std::string::npos ||
        text.find_first_of(hex ? "pP" : "eE") != std::string::npos;
    if (floating) {
        K kind = K::F64;
        if (!text.empty() && (text.back() == 'f' || text.back() == 'F')) {
            kind = K::F32;
            text.pop_back();
        }
        char* end = nullptr;
        errno = 0;
        const double number = std::strtod(text.c_str(), &end);
        if (end != text.c_str()+text.size() || errno == ERANGE || !std::isfinite(number))
            return error<Scalar>(ErrorCode::overflow, "invalid or unrepresentable floating literal");
        return make_float(kind, number);
    }
    bool wide = false;
    if (text.size() >= 2 && (text.substr(text.size()-2) == "ll" ||
                             text.substr(text.size()-2) == "LL")) {
        text.resize(text.size()-2);
        wide = true;
    }
    const int base = hex ? 16 : binary ? 2 : text.size() > 1 && text.front() == '0' ? 8 : 10;
    const char* begin = text.data() + (hex || binary ? 2 : 0);
    const char* end = text.data()+text.size();
    std::uint64_t number = 0;
    const auto parsed = std::from_chars(begin, end, number, base);
    if (begin == end || parsed.ec != std::errc{} || parsed.ptr != end ||
        number > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
        return error<Scalar>(ErrorCode::overflow, "invalid or unsupported integer literal");
    return make_integer(wide || number > std::uint64_t(std::numeric_limits<std::int32_t>::max())
                       ? K::I64 : K::I32, number);
}

K promoted(K kind) {
    return kind == K::I1 || kind == K::I8 || kind == K::I16 ? K::I32 : kind;
}
K common(K a, K b) {
    a = promoted(a); b = promoted(b);
    if (a == K::F64 || b == K::F64) return K::F64;
    if (a == K::F32 || b == K::F32) return K::F32;
    if (a == K::I64 || b == K::I64) return K::I64;
    return K::I32;
}
bool supported_repl(K kind) {
    return kind == K::I1 || kind == K::I8 || kind == K::I16 ||
           kind == K::I32 || kind == K::I64 || floating_kind(kind);
}

int precedence(std::string_view op) {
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

struct Expr {
    enum Kind { number, name, subscript, call, unary, binary, conditional } kind;
    Token token;
    std::vector<std::unique_ptr<Expr>> children;
};
struct ParseFailure { Error error; };
class Parser {
    const std::vector<Token>& tokens_;
    std::size_t pos_, end_;
    std::size_t budget_ = 32768;
    bool eat(std::string_view s) {
        if (pos_ < end_ && tokens_[pos_].text == s) { ++pos_; return true; }
        return false;
    }
    [[noreturn]] void fail(const char* message) {
        throw ParseFailure{{ErrorCode::syntax, std::string(message) + " at byte " +
            std::to_string(pos_ < end_ ? tokens_[pos_].offset :
                           end_ ? tokens_[end_-1].offset+tokens_[end_-1].text.size() : 0)}};
    }
    std::unique_ptr<Expr> prefix(unsigned depth) {
        if (!budget_ || depth > 128) fail("expression depth or token limit");
        --budget_;
        if (pos_ >= end_) fail("expected expression");
        Token token = tokens_[pos_++];
        if (token.text == "+" || token.text == "-" || token.text == "!" || token.text == "~") {
            auto result = std::make_unique<Expr>(Expr{Expr::unary, std::move(token), {}});
            result->children.push_back(prefix(depth+1));
            return result;
        }
        if (token.text == "(") {
            auto result = expression(1, depth+1);
            if (!eat(")")) fail("expected ')'");
            return result;
        }
        if (token.kind == TokenKind::number || token.kind == TokenKind::character_literal)
            return std::make_unique<Expr>(Expr{Expr::number, std::move(token), {}});
        if (token.kind != TokenKind::identifier) fail("expected number or identifier");
        if (eat("[")) {
            auto result = std::make_unique<Expr>(Expr{Expr::subscript, std::move(token), {}});
            result->children.push_back(expression(1, depth+1));
            if (!eat("]")) fail("expected ']' after index");
            return result;
        }
        if (!eat("(")) return std::make_unique<Expr>(Expr{Expr::name, std::move(token), {}});
        auto result = std::make_unique<Expr>(Expr{Expr::call, std::move(token), {}});
        if (!eat(")")) {
            do {
                result->children.push_back(expression(1, depth+1));
            } while (eat(","));
            if (!eat(")")) fail("expected ')' after arguments");
        }
        return result;
    }
    std::unique_ptr<Expr> expression(int min_prec, unsigned depth) {
        auto left = prefix(depth);
        while (pos_ < end_ && precedence(tokens_[pos_].text) >= min_prec) {
            Token op = tokens_[pos_++];
            auto right = expression(precedence(op.text)+1, depth+1);
            auto node = std::make_unique<Expr>(Expr{Expr::binary, std::move(op), {}});
            node->children.push_back(std::move(left));
            node->children.push_back(std::move(right));
            left = std::move(node);
        }
        if (min_prec == 1 && eat("?")) {
            auto node = std::make_unique<Expr>(Expr{Expr::conditional, Token{}, {}});
            node->children.push_back(std::move(left));
            node->children.push_back(expression(1, depth+1));
            if (!eat(":")) fail("expected ':'");
            node->children.push_back(expression(1, depth+1));
            left = std::move(node);
        }
        return left;
    }
public:
    Parser(const std::vector<Token>& t, std::size_t first, std::size_t last)
      : tokens_(t), pos_(first), end_(last) {}
    std::unique_ptr<Expr> parse() {
        auto expr = expression(1, 0);
        if (pos_ != end_) fail("unsupported trailing expression tokens");
        return expr;
    }
};

bool signed_overflow(B op,std::int64_t a,std::int64_t b,K kind) {
    const auto lo = kind == K::I32 ? std::int64_t(std::numeric_limits<std::int32_t>::min()) : std::numeric_limits<std::int64_t>::min();
    const auto hi = kind == K::I32 ? std::int64_t(std::numeric_limits<std::int32_t>::max()) : std::numeric_limits<std::int64_t>::max();
    if (op == B::Add) return b > 0 ? a > hi-b : b < 0 && a < lo-b;
    if (op == B::Sub) return b < 0 ? a > hi+b : b > 0 && a < lo+b;
    if (op == B::Mul && a && b) {
        if (a > 0) return b > 0 ? a > hi/b : b < lo/a;
        return b > 0 ? a < lo/b : a < hi/b;
    }
    return false;
}

Result<Scalar> eval(const Expr& node,const Lookup& lookup,const Invoke& invoke,const ArrayLookup& subscript,unsigned depth) {
    if (depth > 128) return error<Scalar>(ErrorCode::limit,"expression evaluation depth exceeded");
    auto child = [&](std::size_t i){ return eval(*node.children[i],lookup,invoke,subscript,depth+1); };
    if (node.kind == Expr::number) return literal(node.token);
    if (node.kind == Expr::name) {
        if (node.token.text == "true" || node.token.text == "false") return boolean(node.token.text=="true");
        if (!lookup) return error<Scalar>(ErrorCode::missing_symbol,"identifier lookup unavailable");
        return lookup(node.token.text);
    }
    if (node.kind == Expr::subscript) {
        if (!subscript) return error<Scalar>(ErrorCode::type,"array indexing unavailable");
        auto index = child(0);
        if (!index) return index;
        return subscript(node.token.text, *index);
    }
    if (node.kind == Expr::call) {
        if (!invoke) return error<Scalar>(ErrorCode::missing_symbol,"function invocation unavailable");
        std::vector<Scalar> args;
        for (std::size_t i=0;i<node.children.size();++i) {
            auto a = child(i); if (!a) return a;
            args.push_back(*a);
        }
        return invoke(node.token.text,args);
    }
    auto a=child(0);
    if (!a) return a;
    if (!supported_repl(a->kind)) return error<Scalar>(ErrorCode::type,"unsupported expression operand");
    if (node.kind==Expr::conditional) return child(truth(*a)?1:2);
    const auto& op=node.token.text;
    if (node.kind==Expr::unary) {
        if (op=="!") return boolean(!truth(*a));
        auto v=convert_repl_value(*a,promoted(a->kind));
        if (!v) return v;
        if (op=="+") return v;
        if (op=="~" && !integer_kind(v->kind)) return error<Scalar>(ErrorCode::type,"bitwise complement requires integer");
        if (op=="-" && integer_kind(v->kind) && signed_overflow(B::Sub,0,signed_value(*v),v->kind))
            return error<Scalar>(ErrorCode::overflow,"signed negation overflow");
        return unary(op=="-"?U::Neg:U::BitNot,*v);
    }
    if (op=="&&" && !truth(*a)) return boolean(false);
    if (op=="||" && truth(*a)) return boolean(true);
    auto b=child(1); if (!b) return b;
    if (!supported_repl(b->kind)) return error<Scalar>(ErrorCode::type,"unsupported expression operand");
    if (op=="&&" || op=="||") return boolean(truth(*b));
    auto kind=common(a->kind,b->kind);
    auto x=convert_repl_value(*a,kind), y=convert_repl_value(*b,kind);
    if (!x) return x; if (!y) return y;
    std::optional<P> predicate;
    if(op=="==") predicate=P::Eq; else if(op=="!=") predicate=P::Ne;
    else if(op=="<") predicate=P::Lt; else if(op=="<=") predicate=P::Le;
    else if(op==">") predicate=P::Gt; else if(op==">=") predicate=P::Ge;
    if(predicate){auto result=compare(*predicate,*x,*y); if(!result)return result; return boolean(truth(*result));}
    B operation;
    if(op=="+") operation=B::Add; else if(op=="-") operation=B::Sub; else if(op=="*") operation=B::Mul;
    else if(op=="/") operation=B::Div; else if(op=="%") operation=B::Mod;
    else if(op=="&") operation=B::And; else if(op=="|") operation=B::Or; else if(op=="^") operation=B::Xor;
    else if(op=="<<") operation=B::Shl; else if(op==">>") operation=B::Shr;
    else return error<Scalar>(ErrorCode::unsupported,"unsupported expression operator");
    if(integer_kind(kind)){
        if(signed_overflow(operation,signed_value(*x),signed_value(*y),kind))
            return error<Scalar>(ErrorCode::overflow,"signed arithmetic overflow");
        if(operation==B::Shl){
            const auto left=signed_value(*x), shift=signed_value(*y);
            const auto bits=lowir::integer_bits(kind);
            const auto hi=kind==K::I32?std::uint64_t(std::numeric_limits<std::int32_t>::max()):std::uint64_t(std::numeric_limits<std::int64_t>::max());
            if(left<0 || shift<0 || shift>=bits || std::uint64_t(left)>(hi>>shift))
                return error<Scalar>(ErrorCode::overflow,"invalid signed left shift");
        }
    }
    return binary(operation,*x,*y);
}
}

Result<Scalar> convert_repl_value(Scalar value,K target) {
    if (!supported_repl(value.kind) || !supported_repl(target))
        return error<Scalar>(ErrorCode::type,"unsupported REPL scalar conversion");
    if (target==K::I1) return boolean(truth(value));
    if (target==value.kind) return Result<Scalar>::success(value);
    if(floating_kind(target)){
        if(floating_kind(value.kind)) return make_float(target,float_value(value));
        return make_float(target,static_cast<double>(signed_value(value)));
    }
    if(floating_kind(value.kind)) return convert(lowir::ConvertOp::FPToSI,value,target);
    const auto number=signed_value(value);
    if(target==K::I32 && (number<std::numeric_limits<std::int32_t>::min() || number>std::numeric_limits<std::int32_t>::max()))
        return error<Scalar>(ErrorCode::overflow,"integer conversion exceeds int range");
    return make_integer(target,static_cast<std::uint64_t>(number));
}

Result<Scalar> convert_repl_list_element(Scalar value, K target) {
    const auto narrowing = [] {
        return error<Scalar>(ErrorCode::type, "narrowing scalar list initialization");
    };
    if (integer_kind(target) && floating_kind(value.kind)) return narrowing();
    auto converted = convert_repl_value(value, target);
    if (!converted && converted.error.code == ErrorCode::overflow) return narrowing();
    if (!converted) return converted;
    if (integer_kind(target)) {
        if (signed_value(value) != signed_value(*converted)) return narrowing();
    } else if (value.kind != target) {
        const auto number = floating_kind(value.kind) ? static_cast<long double>(float_value(value))
            : static_cast<long double>(signed_value(value));
        if (number != static_cast<long double>(float_value(*converted))) return narrowing();
    }
    return converted;
}

Result<std::optional<std::string>> repl_reference_name(const std::vector<Token>& tokens) {
    using Name = std::optional<std::string>;
    if (tokens.empty()) return error<Name>(ErrorCode::syntax, "empty reference initializer");
    try {
        Parser parser(tokens, 0, tokens.size());
        auto expression = parser.parse();
        if (expression->kind == Expr::name && expression->token.text != "true" &&
            expression->token.text != "false")
            return Result<Name>::success(expression->token.text);
        if (expression->kind == Expr::subscript || expression->kind == Expr::conditional)
            return error<Name>(ErrorCode::unsupported, "array-element and conditional reference bindings are unsupported");
        return Result<Name>::success(Name{});
    } catch (const ParseFailure& failure) {
        return Result<Name>::failure(failure.error);
    }
}

Result<Scalar> evaluate_expression(const std::vector<Token>& tokens,std::size_t first,std::size_t last,
                                  const Lookup& lookup,const Invoke& invoke,const ArrayLookup& subscript) {
    if(first>=last || last>tokens.size()) return error<Scalar>(ErrorCode::syntax,"empty or invalid expression");
    try {
        Parser parser(tokens,first,last);
        return eval(*parser.parse(),lookup,invoke,subscript,0);
    } catch(const ParseFailure& failure){
        return Result<Scalar>::failure(failure.error);
    }
}

} } // namespace cxc::interpret

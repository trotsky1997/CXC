#pragma once

#include "scalar.hpp"
#include "repl_history.hpp"
#include "repl_text.hpp"
#include "repl_array_storage.hpp"
#include "repl_script_arguments.hpp"

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cxc::interpret {

using K = lowir::TypeKind;

enum class TokenKind { identifier, number, punctuation, end, string_literal, character_literal };
struct Token {
    TokenKind kind = TokenKind::end;
    std::string text;
    std::size_t offset = 0;
};

Result<std::vector<Token>> lex_repl(std::string_view source);
using Lookup = std::function<Result<Scalar>(const std::string&)>;
using ArrayLookup = std::function<Result<Scalar>(const std::string&, Scalar)>;
using Invoke = std::function<Result<Scalar>(const std::string&, const std::vector<Scalar>&)>;
Result<Scalar> convert_repl_value(Scalar value, K target);
Result<Scalar> convert_repl_list_element(Scalar value, K target);

inline std::optional<std::string_view> repl_assignment_operator(std::string_view op) {
    if(op=="=") return std::string_view{};
    if(op=="+=" || op=="-=" || op=="*=" || op=="/=" || op=="%=" ||
       op=="&=" || op=="|=" || op=="^=" || op=="<<=" || op==">>=")
        return op.substr(0,op.size()-1);
    return std::nullopt;
}
inline bool repl_increment(std::string_view op) { return op=="++" || op=="--"; }
inline std::vector<Token> repl_update_expression(const Token& name,std::string_view operation,
                                                 std::vector<Token> rhs) {
    if(operation.empty()) return rhs;
    std::vector<Token> result{name,{TokenKind::punctuation,std::string(operation),name.offset},
                             {TokenKind::punctuation,"(",name.offset}};
    result.insert(result.end(),rhs.begin(),rhs.end());
    result.push_back({TokenKind::punctuation,")",name.offset});
    return result;
}
inline std::vector<Token> repl_increment_expression(const Token& name,std::string_view operation) {
    return repl_update_expression(name,operation=="++"?"+":"-",{{TokenKind::number,"1",name.offset}});
}
// Name denotes an existing scalar lvalue; nullopt denotes a supported prvalue.
Result<std::optional<std::string>> repl_reference_name(const std::vector<Token>& tokens);
Result<Scalar> evaluate_expression(const std::vector<Token>& tokens, std::size_t first,
                                   std::size_t last, const Lookup& lookup, const Invoke& invoke,
                                   const ArrayLookup& subscript = {});

struct ReplParameter {
    std::string name;
    K type = K::I32;
    std::optional<Scalar> default_value;
};

struct ReplStatement {
    enum class Kind {
        declaration, assignment, expression, block, conditional, return_value,
        while_loop, break_loop, continue_loop, for_loop, do_loop,
        switch_statement, case_label, default_label
    };
    Kind kind = Kind::expression;
    std::size_t offset = 0;
    std::string name;
    K type = K::I32;
    std::vector<Token> expression;
    std::vector<ReplStatement> body;
    std::vector<ReplStatement> otherwise;
    std::vector<ReplStatement> initializer;
    std::vector<ReplStatement> step;
    bool increment = false;
    Scalar case_value{};
    // Declaration qualifiers. Inferred types are resolved from the initializer.
    bool read_only = false;
    bool inferred = false;
    bool reference = false;
    bool list_initialization = false;
    std::optional<std::string> reference_name;
    std::size_t array_extent = 0;
    bool array_value_initialize = false;
    std::vector<std::vector<Token>> array_initializers;
    std::vector<Token> array_index;
    std::string array_operation;
};

struct ReplFunction {
    std::string name;
    K result = K::I32;
    std::vector<ReplParameter> parameters;
    std::vector<Token> expression;
    std::vector<ReplStatement> body;
    std::string declaration_source;
};

using ReplTypeAliases = std::map<std::string, K, std::less<>>;
using ReplArrays = std::map<std::string, ReplArray, std::less<>>;
using ReplTexts = std::map<std::string, ReplText, std::less<>>;
using ReplConstantValues = std::map<std::string, Scalar, std::less<>>;

Result<K> parse_repl_type(const std::vector<Token>& tokens, std::size_t& cursor,
                         const ReplTypeAliases* aliases = nullptr);
Result<std::vector<ReplStatement>> parse_repl_body(const std::vector<Token>& tokens,
                                                   std::size_t& cursor,
                                                   const ReplTypeAliases* aliases = nullptr);
Result<ReplFunction> parse_repl_function(const std::vector<Token>& tokens,
                                         const ReplTypeAliases* aliases = nullptr);

struct ReplVariable {
    K type = K::I32;
    Scalar value;
    bool read_only = false;
    bool constant_expression = false;
    // References name the owning binding directly. Values exposed by variables()
    // are kept current for both owners and references by Session.
    std::optional<std::string> reference_target = std::nullopt;
};

struct SubmitResult {
    bool has_value = false;
    Scalar value;
    std::string message;
    std::optional<ReplText> text;
};

struct ReplExecutionBudget {
    std::size_t calls = 1024;
    std::size_t statements = 16384;
    unsigned depth = 0;
};

Result<bool> check_repl_static_assert(const std::vector<Token>& tokens);
Result<bool> check_repl_static_assert(const std::vector<Token>& tokens,
                                      const ReplConstantValues& constants);

class Session {
public:
    Result<SubmitResult> submit(std::string_view source);
    void reset();
    // Script invocation arguments remain available across session reset.
    Result<bool> set_script_arguments(const std::vector<std::string_view>& arguments);
    const std::map<std::string, ReplVariable>& variables() const noexcept { return variables_; }
    const std::map<std::string, ReplFunction>& functions() const noexcept { return functions_; }
    const ReplTexts& texts() const noexcept { return texts_; }
    const ReplArrays& arrays() const noexcept { return arrays_; }
    const ReplHistory& history() const noexcept { return history_; }
    const ReplTypeAliases& types() const noexcept { return aliases_; }

private:
    std::map<std::string, ReplVariable> variables_;
    std::map<std::string, ReplFunction> functions_;
    ReplTexts texts_;
    ReplArrays arrays_;
    std::optional<ReplScriptArguments> script_arguments_;
    ReplTypeAliases aliases_;
    ReplHistory history_{1000, 1024 * 1024};
    Result<SubmitResult> submit_impl(std::string_view source);
    Result<Scalar> invoke(const std::string& name, const std::vector<Scalar>& arguments,
                          ReplExecutionBudget& budget);
    Result<Scalar> evaluate(const std::vector<Token>& tokens, ReplExecutionBudget& budget);
};

} // namespace cxc::interpret

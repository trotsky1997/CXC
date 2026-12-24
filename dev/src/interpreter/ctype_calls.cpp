#include "ctype_calls.hpp"

#include <cstdint>

namespace cxc { namespace interpret {
namespace {
using K = lowir::TypeKind;

enum class Operation {
    alpha, alnum, digit, xdigit, space, blank, print, graph, punct,
    cntrl, lower, upper, tolower, toupper
};

struct Entry {
    std::string_view name;
    Operation operation;
};

constexpr Entry entries[] = {
    {"isalpha", Operation::alpha}, {"isalnum", Operation::alnum},
    {"isdigit", Operation::digit}, {"isxdigit", Operation::xdigit},
    {"isspace", Operation::space}, {"isblank", Operation::blank},
    {"isprint", Operation::print}, {"isgraph", Operation::graph},
    {"ispunct", Operation::punct}, {"iscntrl", Operation::cntrl},
    {"islower", Operation::lower}, {"isupper", Operation::upper},
    {"tolower", Operation::tolower}, {"toupper", Operation::toupper}
};

bool between(int c, int first, int last) noexcept {
    return c >= first && c <= last;
}

int evaluate(Operation op, int c) noexcept {
    const bool upper = between(c, 0x41, 0x5a);
    const bool lower = between(c, 0x61, 0x7a);
    const bool alpha = upper || lower;
    const bool digit = between(c, 0x30, 0x39);
    const bool graph = between(c, 0x21, 0x7e);
    switch (op) {
    case Operation::alpha: return alpha;
    case Operation::alnum: return alpha || digit;
    case Operation::digit: return digit;
    case Operation::xdigit:
        return digit || between(c, 0x41, 0x46) || between(c, 0x61, 0x66);
    case Operation::space: return between(c, 0x09, 0x0d) || c == 0x20;
    case Operation::blank: return c == 0x09 || c == 0x20;
    case Operation::print: return between(c, 0x20, 0x7e);
    case Operation::graph: return graph;
    case Operation::punct: return graph && !alpha && !digit;
    case Operation::cntrl: return between(c, 0, 0x1f) || c == 0x7f;
    case Operation::lower: return lower;
    case Operation::upper: return upper;
    case Operation::tolower: return upper ? c + 0x20 : c;
    case Operation::toupper: return lower ? c - 0x20 : c;
    }
    return c;
}
}

Result<RuntimeValue> ctype_call(std::string_view external_name,
    const lowir::Signature& signature,
    const std::vector<lowir::Parameter>& parameters,
    const std::vector<RuntimeValue>& arguments) {
    const Entry* entry = nullptr;
    for (const auto& candidate : entries) {
        if (candidate.name == external_name) {
            entry = &candidate;
            break;
        }
    }
    if (!entry)
        return Result<RuntimeValue>::failure(ErrorCode::unsupported, "unsupported ctype function");
    if (signature.parameter_count != 1 || arguments.size() != 1)
        return Result<RuntimeValue>::failure(ErrorCode::type, "ctype requires one argument");
    const std::size_t first = signature.first_parameter;
    if (first >= parameters.size())
        return Result<RuntimeValue>::failure(ErrorCode::malformed, "invalid ctype parameter index");
    if (!(signature.result == lowir::Type::scalar(K::I32)) ||
        !(parameters[first].type == lowir::Type::scalar(K::I32)))
        return Result<RuntimeValue>::failure(ErrorCode::type, "ctype requires an I32 signature");
    const auto* scalar = std::get_if<Scalar>(&arguments[0]);
    if (!scalar || scalar->kind != K::I32)
        return Result<RuntimeValue>::failure(ErrorCode::type, "ctype requires an I32 value");
    const auto value = signed_value(*scalar);
    if (value < -1 || value > 255)
        return Result<RuntimeValue>::failure(ErrorCode::bounds, "ctype argument outside EOF or unsigned byte range");
    const int answer = evaluate(entry->operation, static_cast<int>(value));
    auto result = make_integer(K::I32, static_cast<std::uint64_t>(answer));
    if (!result) return Result<RuntimeValue>::failure(result.error);
    return Result<RuntimeValue>::success(RuntimeValue{*result});
}

} } // namespace cxc::interpret

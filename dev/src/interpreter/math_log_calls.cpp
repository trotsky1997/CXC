#include "math_log_calls.hpp"

#include <cmath>
#include <cstddef>

namespace cxc { namespace interpret {
namespace {
using K = lowir::TypeKind;
using Ret = Result<RuntimeValue>;

enum class Operation { exp, exp2, expm1, log, log2, log10, log1p, cbrt };

bool find_operation(std::string_view name, Operation& op) {
    if (name == "exp") op = Operation::exp;
    else if (name == "exp2") op = Operation::exp2;
    else if (name == "expm1") op = Operation::expm1;
    else if (name == "log") op = Operation::log;
    else if (name == "log2") op = Operation::log2;
    else if (name == "log10") op = Operation::log10;
    else if (name == "log1p") op = Operation::log1p;
    else if (name == "cbrt") op = Operation::cbrt;
    else return false;
    return true;
}

// The float instantiation selects the float overloads of the host functions.
template<class T> T evaluate(Operation op, T x) {
    switch (op) {
    case Operation::exp: return std::exp(x);
    case Operation::exp2: return std::exp2(x);
    case Operation::expm1: return std::expm1(x);
    case Operation::log: return std::log(x);
    case Operation::log2: return std::log2(x);
    case Operation::log10: return std::log10(x);
    case Operation::log1p: return std::log1p(x);
    case Operation::cbrt: return std::cbrt(x);
    }
    return x;
}
}

Ret math_log_call(std::string_view name, const lowir::Signature& signature,
    const std::vector<lowir::Parameter>& parameters,
    const std::vector<RuntimeValue>& args) {
    const bool single = !name.empty() && name.back() == 'f';
    const auto base = single ? name.substr(0, name.size() - 1) : name;
    Operation op{};
    if (!find_operation(base, op))
        return Ret::failure(ErrorCode::external_call, "unsupported exponential or logarithmic function name");

    const std::size_t first = signature.first_parameter;
    if (signature.boundary.arity != ir_model::CAM_FIXED || signature.parameter_count != 1 ||
        args.size() != 1 || first >= parameters.size())
        return Ret::failure(ErrorCode::malformed, "math call arguments do not match signature");
    if (!std::holds_alternative<Scalar>(args[0]))
        return Ret::failure(ErrorCode::type, "math call requires a scalar argument");

    const K expected = single ? K::F32 : K::F64;
    const Scalar scalar = std::get<Scalar>(args[0]);
    if (signature.result.kind() != expected || parameters[first].type.kind() != expected || scalar.kind != expected)
        return Ret::failure(ErrorCode::type, "math argument and result types must match function name");

    const double input = float_value(scalar);
    const double result = single ? double(evaluate(op, float(input))) : evaluate(op, input);
    auto value = make_float(expected, result);
    if (!value) return Ret::failure(value.error);
    return Ret::success(RuntimeValue{*value});
}

} } // namespace cxc::interpret

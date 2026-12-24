#include "math_hyperbolic_calls.hpp"

#include <cmath>

namespace cxc { namespace interpret {
namespace {
using K = lowir::TypeKind;
using Ret = Result<RuntimeValue>;
}

Ret math_hyperbolic_call(HyperbolicMathFunction function, std::string_view name,
    const lowir::Signature& signature, const std::vector<lowir::Parameter>& parameters,
    const std::vector<RuntimeValue>& arguments) {
    if (signature.boundary.arity != ir_model::CAM_FIXED ||
        signature.parameter_count != arguments.size() ||
        std::size_t(signature.first_parameter) > parameters.size() ||
        arguments.size() > parameters.size() - std::size_t(signature.first_parameter))
        return Ret::failure(ErrorCode::malformed, "hyperbolic arguments do not match signature");

    bool single = false;
    bool matches = false;
    switch (function) {
    case HyperbolicMathFunction::Sinh:
        matches = name == "sinh" || name == "sinhf";
        single = name == "sinhf";
        break;
    case HyperbolicMathFunction::Cosh:
        matches = name == "cosh" || name == "coshf";
        single = name == "coshf";
        break;
    case HyperbolicMathFunction::Tanh:
        matches = name == "tanh" || name == "tanhf";
        single = name == "tanhf";
        break;
    case HyperbolicMathFunction::Asinh:
        matches = name == "asinh" || name == "asinhf";
        single = name == "asinhf";
        break;
    case HyperbolicMathFunction::Acosh:
        matches = name == "acosh" || name == "acoshf";
        single = name == "acoshf";
        break;
    case HyperbolicMathFunction::Atanh:
        matches = name == "atanh" || name == "atanhf";
        single = name == "atanhf";
        break;
    default:
        return Ret::failure(ErrorCode::external_call, "unsupported hyperbolic function");
    }
    if (!matches || arguments.size() != 1)
        return Ret::failure(ErrorCode::external_call,
            "hyperbolic function name or arity is not supported");

    const K expected = single ? K::F32 : K::F64;
    if (signature.result.kind() != expected)
        return Ret::failure(ErrorCode::type,
            "hyperbolic result type does not match function name");
    if (!std::holds_alternative<Scalar>(arguments[0]) ||
        parameters[std::size_t(signature.first_parameter)].type.kind() != expected ||
        std::get<Scalar>(arguments[0]).kind != expected)
        return Ret::failure(ErrorCode::type,
            "hyperbolic argument type does not match function name");

    const double x = float_value(std::get<Scalar>(arguments[0]));
    double value = 0.0;
    switch (function) {
    case HyperbolicMathFunction::Sinh:
        value = single ? double(::sinhf(float(x))) : ::sinh(x);
        break;
    case HyperbolicMathFunction::Cosh:
        value = single ? double(::coshf(float(x))) : ::cosh(x);
        break;
    case HyperbolicMathFunction::Tanh:
        value = single ? double(::tanhf(float(x))) : ::tanh(x);
        break;
    case HyperbolicMathFunction::Asinh:
        value = single ? double(::asinhf(float(x))) : ::asinh(x);
        break;
    case HyperbolicMathFunction::Acosh:
        value = single ? double(::acoshf(float(x))) : ::acosh(x);
        break;
    case HyperbolicMathFunction::Atanh:
        value = single ? double(::atanhf(float(x))) : ::atanh(x);
        break;
    default:
        return Ret::failure(ErrorCode::external_call, "unsupported hyperbolic function");
    }
    auto scalar = make_float(expected, value);
    if (!scalar) return Ret::failure(scalar.error);
    return Ret::success(RuntimeValue{*scalar});
}

} } // namespace cxc::interpret

#include "math_special_calls.hpp"

#include <cmath>

namespace cxc { namespace interpret {
namespace {
using K = lowir::TypeKind;
using Ret = Result<RuntimeValue>;
}

Ret math_special_call(SpecialMathFunction function, std::string_view name,
    const lowir::Signature& signature, const std::vector<lowir::Parameter>& parameters,
    const std::vector<RuntimeValue>& arguments) {
    if (signature.boundary.arity != ir_model::CAM_FIXED ||
        signature.parameter_count != arguments.size() ||
        std::size_t(signature.first_parameter) > parameters.size() ||
        arguments.size() > parameters.size() - std::size_t(signature.first_parameter))
        return Ret::failure(ErrorCode::malformed, "special math arguments do not match signature");

    bool single = false;
    bool matches = false;
    switch (function) {
    case SpecialMathFunction::Erf:
        matches = name == "erf" || name == "erff";
        single = name == "erff";
        break;
    case SpecialMathFunction::Erfc:
        matches = name == "erfc" || name == "erfcf";
        single = name == "erfcf";
        break;
    case SpecialMathFunction::Tgamma:
        matches = name == "tgamma" || name == "tgammaf";
        single = name == "tgammaf";
        break;
    case SpecialMathFunction::Lgamma:
        matches = name == "lgamma" || name == "lgammaf";
        single = name == "lgammaf";
        break;
    default:
        return Ret::failure(ErrorCode::external_call, "unsupported special math function");
    }
    if (!matches || arguments.size() != 1)
        return Ret::failure(ErrorCode::external_call,
            "special math function name or arity is not supported");

    const K expected = single ? K::F32 : K::F64;
    if (signature.result.kind() != expected)
        return Ret::failure(ErrorCode::type,
            "special math result type does not match function name");
    if (!std::holds_alternative<Scalar>(arguments[0]) ||
        parameters[std::size_t(signature.first_parameter)].type.kind() != expected ||
        std::get<Scalar>(arguments[0]).kind != expected)
        return Ret::failure(ErrorCode::type,
            "special math argument type does not match function name");

    const double x = float_value(std::get<Scalar>(arguments[0]));
    double value = 0.0;
    switch (function) {
    case SpecialMathFunction::Erf:
        value = single ? double(::erff(float(x))) : ::erf(x);
        break;
    case SpecialMathFunction::Erfc:
        value = single ? double(::erfcf(float(x))) : ::erfc(x);
        break;
    case SpecialMathFunction::Tgamma:
        value = single ? double(::tgammaf(float(x))) : ::tgamma(x);
        break;
    case SpecialMathFunction::Lgamma:
        value = single ? double(::lgammaf(float(x))) : ::lgamma(x);
        break;
    default:
        return Ret::failure(ErrorCode::external_call, "unsupported special math function");
    }
    auto scalar = make_float(expected, value);
    if (!scalar) return Ret::failure(scalar.error);
    return Ret::success(RuntimeValue{*scalar});
}

} } // namespace cxc::interpret

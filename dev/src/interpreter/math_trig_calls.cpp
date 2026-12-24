#include "math_trig_calls.hpp"

#include <cmath>

namespace cxc { namespace interpret {
namespace {
using K = lowir::TypeKind;
using Ret = Result<RuntimeValue>;
}

Ret math_trig_call(TrigMathFunction function, std::string_view name,
    const lowir::Signature& signature, const std::vector<lowir::Parameter>& parameters,
    const std::vector<RuntimeValue>& arguments) {
    if (signature.parameter_count != arguments.size() ||
        std::size_t(signature.first_parameter) > parameters.size() ||
        arguments.size() > parameters.size() - std::size_t(signature.first_parameter))
        return Ret::failure(ErrorCode::malformed, "trigonometric arguments do not match signature");

    bool single = false;
    bool matches = false;
    std::size_t arity = 1;
    switch (function) {
    case TrigMathFunction::Tan:
        matches = name == "tan" || name == "tanf";
        single = name == "tanf";
        break;
    case TrigMathFunction::Asin:
        matches = name == "asin" || name == "asinf";
        single = name == "asinf";
        break;
    case TrigMathFunction::Acos:
        matches = name == "acos" || name == "acosf";
        single = name == "acosf";
        break;
    case TrigMathFunction::Atan:
        matches = name == "atan" || name == "atanf";
        single = name == "atanf";
        break;
    case TrigMathFunction::Atan2:
        matches = name == "atan2" || name == "atan2f";
        single = name == "atan2f";
        arity = 2;
        break;
    case TrigMathFunction::Hypot:
        matches = name == "hypot" || name == "hypotf";
        single = name == "hypotf";
        arity = 2;
        break;
    default:
        return Ret::failure(ErrorCode::external_call, "unsupported trigonometric function");
    }
    if (!matches || arguments.size() != arity)
        return Ret::failure(ErrorCode::external_call, "trigonometric function name or arity is not supported");

    const K expected = single ? K::F32 : K::F64;
    if (signature.result.kind() != expected)
        return Ret::failure(ErrorCode::type, "trigonometric result type does not match function name");
    for (std::size_t i = 0; i < arity; ++i) {
        if (!std::holds_alternative<Scalar>(arguments[i]) ||
            parameters[std::size_t(signature.first_parameter) + i].type.kind() != expected ||
            std::get<Scalar>(arguments[i]).kind != expected)
            return Ret::failure(ErrorCode::type, "trigonometric argument type does not match function name");
    }

    const double x = float_value(std::get<Scalar>(arguments[0]));
    const double y = arity == 2 ? float_value(std::get<Scalar>(arguments[1])) : 0.0;
    double value = 0.0;
    switch (function) {
    case TrigMathFunction::Tan:
        value = single ? double(::tanf(float(x))) : ::tan(x);
        break;
    case TrigMathFunction::Asin:
        value = single ? double(::asinf(float(x))) : ::asin(x);
        break;
    case TrigMathFunction::Acos:
        value = single ? double(::acosf(float(x))) : ::acos(x);
        break;
    case TrigMathFunction::Atan:
        value = single ? double(::atanf(float(x))) : ::atan(x);
        break;
    case TrigMathFunction::Atan2:
        value = single ? double(::atan2f(float(x), float(y))) : ::atan2(x, y);
        break;
    case TrigMathFunction::Hypot:
        value = single ? double(::hypotf(float(x), float(y))) : ::hypot(x, y);
        break;
    default:
        return Ret::failure(ErrorCode::external_call, "unsupported trigonometric function");
    }
    auto scalar = make_float(expected, value);
    if (!scalar) return Ret::failure(scalar.error);
    return Ret::success(RuntimeValue{*scalar});
}

} } // namespace cxc::interpret

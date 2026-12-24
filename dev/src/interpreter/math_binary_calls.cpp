#include "math_binary_calls.hpp"

#include <cmath>
#include <string>

namespace cxc { namespace interpret {
namespace {
using K = lowir::TypeKind;
using Ret = Result<RuntimeValue>;

Ret fail(ErrorCode code, const char* message) {
    return Ret::failure(code, message);
}

Ret float_result(K kind, double value) {
    auto scalar = make_float(kind, value);
    if (!scalar) return Ret::failure(scalar.error);
    return Ret::success(RuntimeValue{*scalar});
}
}

Ret math_binary_call(BinaryMathFunction function, std::string_view name,
    const lowir::Signature& signature, const std::vector<lowir::Parameter>& parameters,
    const std::vector<RuntimeValue>& args) {
    if (signature.parameter_count != args.size() || parameters.size() <
        std::size_t(signature.first_parameter) + signature.parameter_count)
        return fail(ErrorCode::malformed, "math call arguments do not match signature");
    if (args.size() != 2)
        return fail(ErrorCode::external_call, "unsupported math call shape");

    const bool single = name == "atan2f" || name == "hypotf" || name == "fmodf" ||
        name == "remainderf" || name == "copysignf" || name == "fminf" || name == "fmaxf";
    const bool name_matches =
        (function == BinaryMathFunction::Atan2 && (name == "atan2" || name == "atan2f")) ||
        (function == BinaryMathFunction::Hypot && (name == "hypot" || name == "hypotf")) ||
        (function == BinaryMathFunction::Fmod && (name == "fmod" || name == "fmodf")) ||
        (function == BinaryMathFunction::Remainder && (name == "remainder" || name == "remainderf")) ||
        (function == BinaryMathFunction::Copysign && (name == "copysign" || name == "copysignf")) ||
        (function == BinaryMathFunction::Fmin && (name == "fmin" || name == "fminf")) ||
        (function == BinaryMathFunction::Fmax && (name == "fmax" || name == "fmaxf"));
    if (!name_matches)
        return fail(ErrorCode::external_call, "math function name does not match allowlist");
    for (const auto& value : args)
        if (!std::holds_alternative<Scalar>(value))
            return fail(ErrorCode::type, "math call requires scalar arguments");

    const K expected = single ? K::F32 : K::F64;
    if (signature.result.kind() != expected)
        return fail(ErrorCode::type, "math result type does not match function name");
    for (std::size_t i = 0; i < args.size(); ++i)
        if (parameters[signature.first_parameter + i].type.kind() != expected ||
            std::get<Scalar>(args[i]).kind != expected)
            return fail(ErrorCode::type, "math argument type does not match function name");

    const double x = float_value(std::get<Scalar>(args[0]));
    const double y = float_value(std::get<Scalar>(args[1]));
    double result = 0;
    if (function == BinaryMathFunction::Atan2)
        result = single ? double(::atan2f(float(x), float(y))) : ::atan2(x, y);
    else if (function == BinaryMathFunction::Hypot)
        result = single ? double(::hypotf(float(x), float(y))) : ::hypot(x, y);
    else if (function == BinaryMathFunction::Fmod)
        result = single ? double(::fmodf(float(x), float(y))) : ::fmod(x, y);
    else if (function == BinaryMathFunction::Remainder)
        result = single ? double(::remainderf(float(x), float(y))) : ::remainder(x, y);
    else if (function == BinaryMathFunction::Copysign)
        result = single ? double(::copysignf(float(x), float(y))) : ::copysign(x, y);
    else if (function == BinaryMathFunction::Fmin)
        result = single ? double(::fminf(float(x), float(y))) : ::fmin(x, y);
    else
        result = single ? double(::fmaxf(float(x), float(y))) : ::fmax(x, y);
    return float_result(expected, result);
}

} } // namespace cxc::interpret

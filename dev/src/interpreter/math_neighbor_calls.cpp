#include "math_neighbor_calls.hpp"

#include <cmath>
#include <cstddef>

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

Ret math_neighbor_call(NeighborMathFunction function, std::string_view name,
    const lowir::Signature& signature, const std::vector<lowir::Parameter>& parameters,
    const std::vector<RuntimeValue>& args) {
    const std::size_t first = signature.first_parameter;
    const std::size_t count = signature.parameter_count;
    if (count != args.size() || first > parameters.size() ||
        count > parameters.size() - first)
        return fail(ErrorCode::malformed, "math call arguments do not match signature");
    if (args.size() != 2)
        return fail(ErrorCode::external_call, "unsupported math call shape");

    const bool single = name == "fdimf" || name == "nextafterf";
    const bool name_matches =
        (function == NeighborMathFunction::Fdim && (name == "fdim" || name == "fdimf")) ||
        (function == NeighborMathFunction::Nextafter && (name == "nextafter" || name == "nextafterf"));
    if (!name_matches)
        return fail(ErrorCode::external_call, "math function name does not match allowlist");
    for (const auto& value : args)
        if (!std::holds_alternative<Scalar>(value))
            return fail(ErrorCode::type, "math call requires scalar arguments");

    const K expected = single ? K::F32 : K::F64;
    if (signature.result.kind() != expected)
        return fail(ErrorCode::type, "math result type does not match function name");
    for (std::size_t i = 0; i < args.size(); ++i)
        if (parameters[first + i].type.kind() != expected ||
            std::get<Scalar>(args[i]).kind != expected)
            return fail(ErrorCode::type, "math argument type does not match function name");

    const double x = float_value(std::get<Scalar>(args[0]));
    const double y = float_value(std::get<Scalar>(args[1]));
    double result;
    if (function == NeighborMathFunction::Fdim)
        result = single ? double(std::fdim(float(x), float(y))) : std::fdim(x, y);
    else
        result = single ? double(std::nextafter(float(x), float(y))) : std::nextafter(x, y);
    return float_result(expected, result);
}

} } // namespace cxc::interpret

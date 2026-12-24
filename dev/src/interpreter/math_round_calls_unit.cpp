#include "math_round_calls.hpp"

#include <cassert>
#include <cmath>
#include <limits>
#include <vector>

namespace cxc { namespace interpret {
namespace {
// Exercise the host functions directly through the public dispatch interface.
// The enclosing interpreter unit runner can invoke this function.
void check_rounding_function(std::string_view name, lowir::TypeKind kind,
    double input, double expected) {
    lowir::Signature signature{};
    signature.parameter_count = 1;
    signature.result = lowir::Type{kind};
    std::vector<lowir::Parameter> parameters(1);
    parameters[0].type = lowir::Type{kind};

    auto scalar = make_float(kind, input);
    assert(scalar);
    std::vector<RuntimeValue> arguments{RuntimeValue{*scalar}};
    auto result = math_round_call(name, signature, parameters, arguments);
    assert(result);
    assert(std::holds_alternative<Scalar>(*result));
    const Scalar actual = std::get<Scalar>(*result);
    assert(actual.kind == kind);
    assert(float_value(actual) == expected);
}
}

void math_round_calls_unit() {
    using K = lowir::TypeKind;
    check_rounding_function("ceil", K::F64, -1.25, -1.0);
    check_rounding_function("floor", K::F64, -1.25, -2.0);
    check_rounding_function("trunc", K::F64, -1.25, -1.0);
    check_rounding_function("round", K::F64, 2.5, 3.0);
    check_rounding_function("round", K::F64, -2.5, -3.0);
    check_rounding_function("ceilf", K::F32, 1.25, 2.0);
    check_rounding_function("floorf", K::F32, 1.25, 1.0);
    check_rounding_function("truncf", K::F32, -1.25, -1.0);
    check_rounding_function("roundf", K::F32, 2.5, 3.0);

    const double positive_zero = float_value(*make_float(K::F64, 0.0));
    check_rounding_function("trunc", K::F64, positive_zero, positive_zero);

    lowir::Signature signature{};
    signature.parameter_count = 1;
    signature.result = lowir::Type{K::F64};
    std::vector<lowir::Parameter> parameters(1);
    parameters[0].type = lowir::Type{K::F64};
    auto scalar = make_float(K::F64, 1.5);
    std::vector<RuntimeValue> arguments{RuntimeValue{*scalar}};
    auto invalid_name = math_round_call("rint", signature, parameters, arguments);
    assert(!invalid_name && invalid_name.error.code == ErrorCode::external_call);
    auto invalid_type = math_round_call("ceilf", signature, parameters, arguments);
    assert(!invalid_type && invalid_type.error.code == ErrorCode::type);
    arguments.clear();
    auto missing_argument = math_round_call("ceil", signature, parameters, arguments);
    assert(!missing_argument && missing_argument.error.code == ErrorCode::malformed);

    // nearbyint follows the active floating point rounding mode; this assertion
    // checks the usual default mode without depending on a changed process mode.
    check_rounding_function("nearbyint", K::F64, 1.25, 1.0);
    check_rounding_function("nearbyintf", K::F32, 1.75, 2.0);
    const double infinity = (std::numeric_limits<double>::infinity)();
    check_rounding_function("ceil", K::F64, infinity, infinity);
}

} } // namespace cxc::interpret

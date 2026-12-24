#include "math_trig_calls.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace {
using namespace cxc::interpret;
using K = cxc::lowir::TypeKind;
using F = TrigMathFunction;

void require(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "math_trig_calls_unit: %s\n", message);
        std::abort();
    }
}

// The unit executable exercises the same callback contract used by the interpreter.
// Signature and parameter types are supplied by the LowIR type representation.
RuntimeValue floating(K kind, double value) {
    auto result = make_float(kind, value);
    require(bool(result), "make_float failed");
    return RuntimeValue{*result};
}

void check_value(const Result<RuntimeValue>& result, K kind, double expected) {
    require(bool(result), "call failed");
    require(std::holds_alternative<Scalar>(*result), "result is not scalar");
    const auto scalar = std::get<Scalar>(*result);
    require(scalar.kind == kind, "wrong result kind");
    const double actual = float_value(scalar);
    if (std::isnan(expected)) {
        require(std::isnan(actual), "expected NaN");
    } else if (std::isinf(expected) || expected == 0.0) {
        require(actual == expected && std::signbit(actual) == std::signbit(expected),
            "wrong infinity or signed zero");
    } else {
        const double tolerance = kind == K::F32 ? 2e-6 : 2e-14;
        require(std::abs(actual - expected) <= tolerance * std::abs(expected), "wrong result");
    }
}

// Tests below use the project's LowIR type constructors.
cxc::lowir::Signature make_signature(K kind, unsigned arity,
    std::vector<cxc::lowir::Parameter>& parameters) {
    cxc::lowir::Signature signature{};
    signature.result = cxc::lowir::Type{kind};
    signature.first_parameter = 0;
    signature.parameter_count = arity;
    parameters.resize(arity);
    for (auto& parameter : parameters) parameter.type = cxc::lowir::Type{kind};
    return signature;
}

void check_function(F function, const char* name, K kind, unsigned arity,
    double x, double y, double expected) {
    std::vector<cxc::lowir::Parameter> parameters;
    auto signature = make_signature(kind, arity, parameters);
    std::vector<RuntimeValue> args{floating(kind, x)};
    if (arity == 2) args.push_back(floating(kind, y));
    check_value(math_trig_call(function, name, signature, parameters, args), kind, expected);
}

void test_functions() {
    for (const K kind : {K::F32, K::F64}) {
        const bool single = kind == K::F32;
        const double x = 0.5;
        check_function(F::Tan, single ? "tanf" : "tan", kind, 1, x, 0,
            single ? double(::tanf(float(x))) : ::tan(x));
        check_function(F::Asin, single ? "asinf" : "asin", kind, 1, x, 0,
            single ? double(::asinf(float(x))) : ::asin(x));
        check_function(F::Acos, single ? "acosf" : "acos", kind, 1, x, 0,
            single ? double(::acosf(float(x))) : ::acos(x));
        check_function(F::Atan, single ? "atanf" : "atan", kind, 1, x, 0,
            single ? double(::atanf(float(x))) : ::atan(x));
        check_function(F::Atan2, single ? "atan2f" : "atan2", kind, 2, 1, -1,
            single ? double(::atan2f(1.0f, -1.0f)) : ::atan2(1.0, -1.0));
        check_function(F::Hypot, single ? "hypotf" : "hypot", kind, 2, 3, 4, 5);
        check_function(F::Tan, single ? "tanf" : "tan", kind, 1, -0.0, 0, -0.0);
        check_function(F::Atan2, single ? "atan2f" : "atan2", kind, 2, -0.0, 1, -0.0);
        const double infinity = std::numeric_limits<double>::infinity();
        check_function(F::Hypot, single ? "hypotf" : "hypot", kind, 2, infinity, 1, infinity);
        check_function(F::Asin, single ? "asinf" : "asin", kind, 1, 2, 0,
            std::numeric_limits<double>::quiet_NaN());
    }
}

void test_errors() {
    std::vector<cxc::lowir::Parameter> parameters;
    auto signature = make_signature(K::F64, 2, parameters);
    std::vector<RuntimeValue> args{floating(K::F64, 3), floating(K::F64, 4)};
    auto result = math_trig_call(F::Hypot, "hypotf", signature, parameters, args);
    require(!result && result.error.code == ErrorCode::type, "wrong float form accepted");
    result = math_trig_call(F::Hypot, "atan2", signature, parameters, args);
    require(!result && result.error.code == ErrorCode::external_call, "wrong name accepted");
    result = math_trig_call(F::Tan, "tan", signature, parameters, args);
    require(!result && result.error.code == ErrorCode::external_call, "wrong arity accepted");
    args[1] = floating(K::F32, 4);
    result = math_trig_call(F::Hypot, "hypot", signature, parameters, args);
    require(!result && result.error.code == ErrorCode::type, "wrong scalar kind accepted");
    args[1] = floating(K::F64, 4);
    parameters[1].type = cxc::lowir::Type{K::F32};
    result = math_trig_call(F::Hypot, "hypot", signature, parameters, args);
    require(!result && result.error.code == ErrorCode::type, "wrong parameter kind accepted");
    parameters.pop_back();
    result = math_trig_call(F::Hypot, "hypot", signature, parameters, args);
    require(!result && result.error.code == ErrorCode::malformed, "missing parameter accepted");
    args.pop_back();
    result = math_trig_call(F::Hypot, "hypot", signature, parameters, args);
    require(!result && result.error.code == ErrorCode::malformed, "argument count mismatch accepted");
}
}

int main() {
    test_functions();
    test_errors();
    return 0;
}

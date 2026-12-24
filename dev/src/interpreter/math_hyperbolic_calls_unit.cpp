#include "math_hyperbolic_calls.hpp"
#include "test_support.hpp"

#include <cmath>
#include <limits>
#include <string>

namespace cxc::interpret {
namespace {
using K = lowir::TypeKind;

lowir::Signature unary_signature(K kind) {
    lowir::Signature result{};
    result.first_parameter = 1;
    result.parameter_count = 1;
    result.result = lowir::Type::scalar(kind);
    result.boundary.arity = ir_model::CAM_FIXED;
    return result;
}

std::vector<lowir::Parameter> unary_parameters(K kind) {
    lowir::Parameter unused{}, value{};
    unused.type = lowir::Type::scalar(K::I32);
    value.type = lowir::Type::scalar(kind);
    return {unused, value};
}

TEST(MathHyperbolicCalls, EvaluatesEveryFloatAndDoubleName) {
    struct Case { HyperbolicMathFunction op; const char* name; double x, expected; };
    const Case cases[] = {
        {HyperbolicMathFunction::Sinh, "sinh", 0.0, 0.0},
        {HyperbolicMathFunction::Cosh, "cosh", 0.0, 1.0},
        {HyperbolicMathFunction::Tanh, "tanh", 0.0, 0.0},
        {HyperbolicMathFunction::Asinh, "asinh", 0.0, 0.0},
        {HyperbolicMathFunction::Acosh, "acosh", 1.0, 0.0},
        {HyperbolicMathFunction::Atanh, "atanh", 0.0, 0.0}
    };
    for (K kind : {K::F32, K::F64}) for (const auto& item : cases) {
        const auto name = std::string(item.name) + (kind == K::F32 ? "f" : "");
        auto result = math_hyperbolic_call(item.op, name, unary_signature(kind),
            unary_parameters(kind), {test::floating(kind, item.x)});
        ASSERT_TRUE(result) << name << ": " << result.error.message;
        ASSERT_TRUE(std::holds_alternative<Scalar>(*result));
        EXPECT_EQ(std::get<Scalar>(*result).kind, kind);
        EXPECT_DOUBLE_EQ(float_value(std::get<Scalar>(*result)), item.expected);
    }
}

TEST(MathHyperbolicCalls, PreservesSignedZeroAndDomainResults) {
    const auto signature = unary_signature(K::F64);
    const auto parameters = unary_parameters(K::F64);
    auto zero = math_hyperbolic_call(HyperbolicMathFunction::Sinh, "sinh", signature,
        parameters, {test::floating(K::F64, -0.0)});
    ASSERT_TRUE(zero);
    EXPECT_TRUE(std::signbit(float_value(std::get<Scalar>(*zero))));
    auto invalid = math_hyperbolic_call(HyperbolicMathFunction::Acosh, "acosh", signature,
        parameters, {test::floating(K::F64, 0.5)});
    ASSERT_TRUE(invalid);
    EXPECT_TRUE(std::isnan(float_value(std::get<Scalar>(*invalid))));
    auto limit = math_hyperbolic_call(HyperbolicMathFunction::Tanh, "tanh", signature,
        parameters, {test::floating(K::F64, std::numeric_limits<double>::infinity())});
    ASSERT_TRUE(limit);
    EXPECT_DOUBLE_EQ(float_value(std::get<Scalar>(*limit)), 1.0);
}

TEST(MathHyperbolicCalls, RejectsWrongNamesKindsAndParameterRanges) {
    auto signature = unary_signature(K::F64);
    const auto parameters = unary_parameters(K::F64);
    const std::vector<RuntimeValue> arguments{test::floating(K::F64, 1)};
    auto wrong_name = math_hyperbolic_call(HyperbolicMathFunction::Sinh, "cosh", signature, parameters, arguments);
    EXPECT_FALSE(wrong_name);
    EXPECT_EQ(wrong_name.error.code, ErrorCode::external_call);
    auto wrong_kind = math_hyperbolic_call(HyperbolicMathFunction::Sinh, "sinhf", signature, parameters, arguments);
    EXPECT_FALSE(wrong_kind);
    EXPECT_EQ(wrong_kind.error.code, ErrorCode::type);
    signature.first_parameter = 5;
    auto missing = math_hyperbolic_call(HyperbolicMathFunction::Sinh, "sinh", signature, parameters, arguments);
    EXPECT_FALSE(missing);
    EXPECT_EQ(missing.error.code, ErrorCode::malformed);
}

TEST(MathHyperbolicCalls, NormalEngineDispatchUsesExternalDeclaration) {
    test::Parsed input("declare function @cosh(%x : f64) -> f64\n"
        "function @entry(%x : f64) -> f64 {\nblock ^entry:\n"
        "%v = call f64 @cosh(%x)\nreturn f64 %v\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    auto result = Engine(input.program).run("entry", {test::floating(K::F64, 0)});
    ASSERT_TRUE(result) << result.error.message;
    ASSERT_NE(test::scalar(result), nullptr);
    EXPECT_DOUBLE_EQ(float_value(*test::scalar(result)), 1.0);
}
}
}

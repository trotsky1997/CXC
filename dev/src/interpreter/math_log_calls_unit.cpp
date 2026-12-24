#include "math_log_calls.hpp"
#include "test_support.hpp"

#include <cmath>
#include <limits>
#include <string>

namespace cxc::interpret {
namespace {
using K = lowir::TypeKind;

lowir::Signature unary_signature(K kind) {
    lowir::Signature result{};
    result.parameter_count = 1;
    result.result = lowir::Type::scalar(kind);
    result.boundary.arity = ir_model::CAM_FIXED;
    return result;
}
std::vector<lowir::Parameter> unary_parameters(K kind) {
    lowir::Parameter value{};
    value.type = lowir::Type::scalar(kind);
    return {value};
}

TEST(MathLogCalls, EvaluatesExponentialLogarithmicAndCubeRootNames) {
    const struct { const char* name; double input, expected; } cases[] = {
        {"exp", 0, 1}, {"exp2", 3, 8}, {"expm1", 0, 0},
        {"log", 1, 0}, {"log2", 8, 3}, {"log10", 100, 2},
        {"log1p", 0, 0}, {"cbrt", -8, -2}
    };
    for (K kind : {K::F32, K::F64}) for (const auto& item : cases) {
        const auto name = std::string(item.name) + (kind == K::F32 ? "f" : "");
        auto result = math_log_call(name, unary_signature(kind), unary_parameters(kind),
            {test::floating(kind, item.input)});
        ASSERT_TRUE(result) << name << ": " << result.error.message;
        ASSERT_TRUE(std::holds_alternative<Scalar>(*result));
        EXPECT_EQ(std::get<Scalar>(*result).kind, kind);
        EXPECT_NEAR(float_value(std::get<Scalar>(*result)), item.expected,
            kind == K::F32 ? 1e-6 : 1e-14);
    }
}

TEST(MathLogCalls, DedicatedSmallInputAndSpecialValuePaths) {
    for (K kind : {K::F32, K::F64}) {
        const double tiny = kind == K::F32 ? double(float(1e-8)) : 1e-18;
        for (const char* base : {"expm1", "log1p"}) {
            const auto name = std::string(base) + (kind == K::F32 ? "f" : "");
            auto result = math_log_call(name, unary_signature(kind), unary_parameters(kind),
                {test::floating(kind, tiny)});
            ASSERT_TRUE(result);
            EXPECT_NEAR(float_value(std::get<Scalar>(*result)), tiny, tiny * 1e-6);
        }
    }
    auto pole = math_log_call("log", unary_signature(K::F64), unary_parameters(K::F64),
        {test::floating(K::F64, 0)});
    ASSERT_TRUE(pole);
    const auto value = float_value(std::get<Scalar>(*pole));
    EXPECT_TRUE(std::isinf(value));
    EXPECT_TRUE(std::signbit(value));
    auto domain = math_log_call("log", unary_signature(K::F64), unary_parameters(K::F64),
        {test::floating(K::F64, -1)});
    ASSERT_TRUE(domain);
    EXPECT_TRUE(std::isnan(float_value(std::get<Scalar>(*domain))));
}

TEST(MathLogCalls, RejectsMismatchedNamesTypesAndArity) {
    auto signature = unary_signature(K::F32);
    const auto parameters = unary_parameters(K::F32);
    auto wrong = math_log_call("exp", signature, parameters, {test::floating(K::F32, 1)});
    EXPECT_FALSE(wrong);
    EXPECT_EQ(wrong.error.code, ErrorCode::type);
    auto unknown = math_log_call("logff", signature, parameters, {});
    EXPECT_FALSE(unknown);
    EXPECT_EQ(unknown.error.code, ErrorCode::external_call);
    auto missing = math_log_call("expf", signature, parameters, {});
    EXPECT_FALSE(missing);
    EXPECT_EQ(missing.error.code, ErrorCode::malformed);
    signature.boundary.arity = ir_model::CAM_VARIADIC;
    auto variadic = math_log_call("expf", signature, parameters, {test::floating(K::F32, 1)});
    EXPECT_FALSE(variadic);
    EXPECT_EQ(variadic.error.code, ErrorCode::malformed);
}

TEST(MathLogCalls, NormalEngineDispatchUsesSinglePrecisionSignature) {
    test::Parsed input("declare function @log2f(%x : f32) -> f32\n"
        "function @entry(%x : f32) -> f32 {\nblock ^entry:\n"
        "%v = call f32 @log2f(%x)\nreturn f32 %v\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    auto result = Engine(input.program).run("entry", {test::floating(K::F32, 8)});
    ASSERT_TRUE(result) << result.error.message;
    ASSERT_NE(test::scalar(result), nullptr);
    EXPECT_EQ(test::scalar(result)->kind, K::F32);
    EXPECT_DOUBLE_EQ(float_value(*test::scalar(result)), 3.0);
}
}
}

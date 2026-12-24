#include "math_classification_calls.hpp"

#include <gtest/gtest.h>
#include <cmath>
#include <limits>

namespace cxc { namespace interpret {
namespace {
using K = lowir::TypeKind;

Scalar floating_input(K kind, double value) {
    auto r = make_float(kind, value);
    EXPECT_TRUE(r);
    return r ? *r : Scalar{};
}

TEST(MathClassificationCalls, PositiveDifference) {
    for (const auto kind : {K::F32, K::F64}) {
        const auto name = kind == K::F32 ? "fdimf" : "fdim";
        auto x = floating_input(kind, 5);
        auto y = floating_input(kind, 2);
        auto r = math_classification_scalar(name, x, y, kind);
        ASSERT_TRUE(r);
        EXPECT_EQ(float_value(*r), 3);
        r = math_classification_scalar(name, y, x, kind);
        ASSERT_TRUE(r);
        EXPECT_EQ(float_value(*r), 0);
        EXPECT_FALSE(std::signbit(float_value(*r)));
        auto nan = floating_input(kind, std::numeric_limits<double>::quiet_NaN());
        r = math_classification_scalar(name, nan, x, kind);
        ASSERT_TRUE(r);
        EXPECT_TRUE(std::isnan(float_value(*r)));
    }
}

TEST(MathClassificationCalls, MinMaxNaNsAndSignedZeros) {
    for (const auto kind : {K::F32, K::F64}) {
        auto positive = floating_input(kind, 0.0);
        auto negative = floating_input(kind, -0.0);
        auto nan = floating_input(kind, std::numeric_limits<double>::quiet_NaN());
        auto number = floating_input(kind, 7);
        const auto min_name = kind == K::F32 ? "fminf" : "fmin";
        const auto max_name = kind == K::F32 ? "fmaxf" : "fmax";
        for (bool reverse : {false, true}) {
            auto a = reverse ? positive : negative;
            auto b = reverse ? negative : positive;
            auto lo = math_classification_scalar(min_name, a, b, kind);
            auto hi = math_classification_scalar(max_name, a, b, kind);
            ASSERT_TRUE(lo);
            ASSERT_TRUE(hi);
            EXPECT_TRUE(std::signbit(float_value(*lo)));
            EXPECT_FALSE(std::signbit(float_value(*hi)));
            a = reverse ? number : nan;
            b = reverse ? nan : number;
            for (const auto name : {min_name, max_name}) {
                auto r = math_classification_scalar(name, a, b, kind);
                ASSERT_TRUE(r);
                EXPECT_EQ(float_value(*r), 7);
            }
        }
        auto both_nan = math_classification_scalar(min_name, nan, nan, kind);
        ASSERT_TRUE(both_nan);
        EXPECT_TRUE(std::isnan(float_value(*both_nan)));
    }
}

TEST(MathClassificationCalls, SignbitAndErrors) {
    for (const auto kind : {K::F32, K::F64}) {
        for (double value : {0.0, -0.0, 2.0, -2.0}) {
            auto x = floating_input(kind, value);
            auto r = math_classification_scalar("signbit", x, std::nullopt, K::I32);
            ASSERT_TRUE(r);
            EXPECT_EQ(r->kind, K::I32);
            EXPECT_EQ(r->bits, std::signbit(value) ? 1u : 0u);
        }
    }
    auto x = floating_input(K::F64, 1);
    auto unknown = math_classification_scalar("unknown", x, std::nullopt, K::I32);
    ASSERT_FALSE(unknown);
    EXPECT_EQ(unknown.error.code, ErrorCode::unsupported);
    auto arity = math_classification_scalar("fmin", x, std::nullopt, K::F64);
    ASSERT_FALSE(arity);
    EXPECT_EQ(arity.error.code, ErrorCode::external_call);
    auto type = math_classification_scalar("fminf", x, x, K::F32);
    ASSERT_FALSE(type);
    EXPECT_EQ(type.error.code, ErrorCode::type);
    auto predicate_type = math_classification_scalar("signbit", x, std::nullopt, K::F64);
    ASSERT_FALSE(predicate_type);
    EXPECT_EQ(predicate_type.error.code, ErrorCode::type);
}
}
} } // namespace cxc::interpret

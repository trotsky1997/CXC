#include "math_exponent_calls.hpp"

#include <gtest/gtest.h>
#include <cmath>
#include <limits>
#include <vector>

namespace cxc { namespace interpret {
namespace {
using lowir::TypeKind;

TEST(MathExponentCalls, ScalingUsesFloatKindAndSignedExponent)
{
    for (auto kind : {TypeKind::F32, TypeKind::F64}) {
        auto x = make_float(kind, -0.75);
        auto n = make_integer(TypeKind::I32, static_cast<std::uint64_t>(-3));
        ASSERT_TRUE(x);
        ASSERT_TRUE(n);
        auto a = math_ldexp(*x, *n);
        auto b = math_scalbn(*x, *n);
        ASSERT_TRUE(a);
        ASSERT_TRUE(b);
        EXPECT_EQ(a->kind, kind);
        EXPECT_EQ(b->kind, kind);
        EXPECT_EQ(float_value(*a), -0.09375);
        EXPECT_EQ(a->bits, b->bits);
    }
}

TEST(MathExponentCalls, ScalingPreservesSignedZeroAndInfinity)
{
    for (auto kind : {TypeKind::F32, TypeKind::F64}) {
        auto n = make_integer(TypeKind::I32, 100);
        ASSERT_TRUE(n);
        for (double x : {-0.0, 0.0, -std::numeric_limits<double>::infinity(),
                          std::numeric_limits<double>::infinity()}) {
            auto value = make_float(kind, x);
            ASSERT_TRUE(value);
            auto result = math_ldexp(*value, *n);
            ASSERT_TRUE(result);
            EXPECT_EQ(result->bits, value->bits);
        }
    }
}

TEST(MathExponentCalls, FloatScalingHandlesSubnormalAndOverflow)
{
    auto one = make_float(TypeKind::F32, 1.0);
    auto small = make_integer(TypeKind::I32, static_cast<std::uint64_t>(-149));
    auto large = make_integer(TypeKind::I32, 128);
    ASSERT_TRUE(one);
    ASSERT_TRUE(small);
    ASSERT_TRUE(large);
    auto subnormal = math_scalbn(*one, *small);
    auto overflow = math_scalbn(*one, *large);
    ASSERT_TRUE(subnormal);
    ASSERT_TRUE(overflow);
    EXPECT_EQ(subnormal->bits, std::uint64_t(1));
    EXPECT_TRUE(std::isinf(float_value(*overflow)));
}

TEST(MathExponentCalls, IlogbHandlesNormalSubnormalAndSpecialValues)
{
    auto x = make_float(TypeKind::F64, -12.0);
    auto tiny = make_float(TypeKind::F32, std::numeric_limits<float>::denorm_min());
    auto zero = make_float(TypeKind::F64, -0.0);
    auto inf = make_float(TypeKind::F64, std::numeric_limits<double>::infinity());
    auto nan = make_float(TypeKind::F32, std::numeric_limits<float>::quiet_NaN());
    ASSERT_TRUE(x);
    ASSERT_TRUE(tiny);
    ASSERT_TRUE(zero);
    ASSERT_TRUE(inf);
    ASSERT_TRUE(nan);
    auto a = math_ilogb(*x);
    auto b = math_ilogb(*tiny);
    auto c = math_ilogb(*zero);
    auto d = math_ilogb(*inf);
    auto e = math_ilogb(*nan);
    ASSERT_TRUE(a);
    ASSERT_TRUE(b);
    ASSERT_TRUE(c);
    ASSERT_TRUE(d);
    ASSERT_TRUE(e);
    EXPECT_EQ(a->kind, TypeKind::I32);
    EXPECT_EQ(signed_value(*a), 3);
    EXPECT_EQ(signed_value(*b), -149);
    EXPECT_EQ(signed_value(*c), FP_ILOGB0);
    EXPECT_EQ(signed_value(*d), std::numeric_limits<int>::max());
    EXPECT_EQ(signed_value(*e), FP_ILOGBNAN);
}

TEST(MathExponentCalls, FrexpStoresTypedExponentAndReconstructs)
{
    Memory memory;
    auto address = memory.allocate(4);
    ASSERT_TRUE(address);
    for (auto kind : {TypeKind::F32, TypeKind::F64}) {
        auto value = make_float(kind, -12.0);
        ASSERT_TRUE(value);
        auto fraction = math_frexp(*value, memory, *address);
        ASSERT_TRUE(fraction);
        auto exponent = memory.load(*address, TypeKind::I32);
        ASSERT_TRUE(exponent);
        EXPECT_EQ(fraction->kind, kind);
        EXPECT_EQ(float_value(*fraction), -0.75);
        EXPECT_EQ(signed_value(*exponent), 4);
        auto reconstructed = math_ldexp(*fraction, *exponent);
        ASSERT_TRUE(reconstructed);
        EXPECT_EQ(reconstructed->bits, value->bits);
    }
}

TEST(MathExponentCalls, FrexpPreservesZeroAndHandlesSubnormal)
{
    Memory memory;
    auto address = memory.allocate(4);
    ASSERT_TRUE(address);
    auto zero = make_float(TypeKind::F64, -0.0);
    auto tiny = make_float(TypeKind::F64, std::numeric_limits<double>::denorm_min());
    ASSERT_TRUE(zero);
    ASSERT_TRUE(tiny);
    auto fraction = math_frexp(*zero, memory, *address);
    ASSERT_TRUE(fraction);
    EXPECT_EQ(fraction->bits, zero->bits);
    auto exponent = memory.load(*address, TypeKind::I32);
    ASSERT_TRUE(exponent);
    EXPECT_EQ(signed_value(*exponent), 0);
    fraction = math_frexp(*tiny, memory, *address);
    ASSERT_TRUE(fraction);
    exponent = memory.load(*address, TypeKind::I32);
    ASSERT_TRUE(exponent);
    EXPECT_EQ(float_value(*fraction), 0.5);
    EXPECT_EQ(signed_value(*exponent), -1073);
}

TEST(MathExponentCalls, ModfStoresMatchingFloatKind)
{
    for (auto kind : {TypeKind::F32, TypeKind::F64}) {
        Memory memory;
        auto address = memory.allocate(kind == TypeKind::F32 ? 4 : 8);
        auto value = make_float(kind, -3.25);
        ASSERT_TRUE(address);
        ASSERT_TRUE(value);
        auto fraction = math_modf(*value, memory, *address);
        ASSERT_TRUE(fraction);
        auto whole = memory.load(*address, kind);
        ASSERT_TRUE(whole);
        EXPECT_EQ(fraction->kind, kind);
        EXPECT_EQ(float_value(*fraction), -0.25);
        EXPECT_EQ(float_value(*whole), -3.0);
    }
}

TEST(MathExponentCalls, ModfInfinityProducesSignedZero)
{
    Memory memory;
    auto address = memory.allocate(8);
    auto value = make_float(TypeKind::F64, -std::numeric_limits<double>::infinity());
    ASSERT_TRUE(address);
    ASSERT_TRUE(value);
    auto fraction = math_modf(*value, memory, *address);
    ASSERT_TRUE(fraction);
    auto whole = memory.load(*address, TypeKind::F64);
    ASSERT_TRUE(whole);
    EXPECT_EQ(float_value(*whole), -std::numeric_limits<double>::infinity());
    EXPECT_EQ(float_value(*fraction), 0.0);
    EXPECT_TRUE(std::signbit(float_value(*fraction)));
}

TEST(MathExponentCalls, InvalidStoresAndTypesPropagateErrors)
{
    Memory memory;
    auto address = memory.allocate(2);
    auto value = make_float(TypeKind::F64, 1.5);
    auto integer = make_integer(TypeKind::I32, 2);
    ASSERT_TRUE(address);
    ASSERT_TRUE(value);
    ASSERT_TRUE(integer);
    auto f = math_frexp(*value, memory, *address);
    auto m = math_modf(*value, memory, *address);
    auto bad = math_ldexp(*integer, *integer);
    EXPECT_FALSE(f);
    EXPECT_FALSE(m);
    EXPECT_FALSE(bad);
    EXPECT_EQ(bad.error.code, ErrorCode::type);
}

TEST(MathExponentCalls, DispatchChecksNamesKindsAndDestinations)
{
    Memory memory;
    auto address = memory.allocate(4);
    auto value = make_float(TypeKind::F32, 6.0);
    ASSERT_TRUE(address);
    ASSERT_TRUE(value);
    std::vector<Scalar> args{*value};
    auto fraction = math_exponent_call("frexpf", args, &memory, &*address);
    ASSERT_TRUE(fraction);
    EXPECT_EQ(float_value(*fraction), 0.75);
    auto exponent = memory.load(*address, TypeKind::I32);
    ASSERT_TRUE(exponent);
    EXPECT_EQ(signed_value(*exponent), 3);
    auto wrong_kind = math_exponent_call("frexp", args, &memory, &*address);
    auto missing = math_exponent_call("frexpf", args);
    auto unknown = math_exponent_call("unknown", args);
    EXPECT_FALSE(wrong_kind);
    EXPECT_FALSE(missing);
    EXPECT_FALSE(unknown);
    EXPECT_EQ(wrong_kind.error.code, ErrorCode::type);
    EXPECT_EQ(missing.error.code, ErrorCode::invalid_address);
    EXPECT_EQ(unknown.error.code, ErrorCode::unsupported);
}

} // namespace
} } // namespace cxc::interpret

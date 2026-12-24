#include "float_classify_calls.hpp"

#include <gtest/gtest.h>
#include <cmath>
#include <cstdint>

namespace cxc { namespace interpret {
namespace {

using Kind = lowir::TypeKind;
using Call = Result<Scalar> (*)(Scalar, Kind);

void expect_integer(const Result<Scalar>& result, Kind kind, std::uint64_t bits)
{
    ASSERT_TRUE(static_cast<bool>(result)) << result.error.message;
    EXPECT_EQ(result->kind, kind);
    EXPECT_EQ(result->bits, bits);
}

struct Case {
    std::uint64_t bits;
    int category;
    bool negative;
};

void check_cases(Kind kind, const Case* cases, std::size_t count)
{
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto& c = cases[i];
        SCOPED_TRACE(::testing::Message() << "case " << i << ", bits " << c.bits);
        const Scalar value{kind, c.bits};
        expect_integer(float_signbit(value, Kind::I1), Kind::I1, c.negative ? 1 : 0);
        expect_integer(float_isfinite(value, Kind::I32), Kind::I32,
            c.category != FP_INFINITE && c.category != FP_NAN ? 1 : 0);
        expect_integer(float_isnan(value, Kind::I32), Kind::I32, c.category == FP_NAN ? 1 : 0);
        expect_integer(float_isinf(value, Kind::I32), Kind::I32, c.category == FP_INFINITE ? 1 : 0);
        expect_integer(float_isnormal(value, Kind::I32), Kind::I32, c.category == FP_NORMAL ? 1 : 0);
        const auto expected = make_integer(Kind::I32, static_cast<std::uint64_t>(c.category));
        ASSERT_TRUE(static_cast<bool>(expected));
        expect_integer(float_fpclassify(value, Kind::I32), Kind::I32, expected->bits);
    }
}

TEST(FloatClassifyCalls, Binary32CategoriesAndSigns)
{
    const Case cases[] = {
        {UINT64_C(0x00000000), FP_ZERO, false},
        {UINT64_C(0x80000000), FP_ZERO, true},
        {UINT64_C(0x00000001), FP_SUBNORMAL, false},
        {UINT64_C(0x807fffff), FP_SUBNORMAL, true},
        {UINT64_C(0x00800000), FP_NORMAL, false},
        {UINT64_C(0xbf800000), FP_NORMAL, true},
        {UINT64_C(0x7f7fffff), FP_NORMAL, false},
        {UINT64_C(0x7f800000), FP_INFINITE, false},
        {UINT64_C(0xff800000), FP_INFINITE, true},
        {UINT64_C(0x7fc00001), FP_NAN, false},
        {UINT64_C(0xff800001), FP_NAN, true}
    };
    check_cases(Kind::F32, cases, sizeof(cases) / sizeof(cases[0]));
}

TEST(FloatClassifyCalls, Binary64CategoriesAndSigns)
{
    const Case cases[] = {
        {UINT64_C(0x0000000000000000), FP_ZERO, false},
        {UINT64_C(0x8000000000000000), FP_ZERO, true},
        {UINT64_C(0x0000000000000001), FP_SUBNORMAL, false},
        {UINT64_C(0x800fffffffffffff), FP_SUBNORMAL, true},
        {UINT64_C(0x0010000000000000), FP_NORMAL, false},
        {UINT64_C(0xbff0000000000000), FP_NORMAL, true},
        {UINT64_C(0x7fefffffffffffff), FP_NORMAL, false},
        {UINT64_C(0x7ff0000000000000), FP_INFINITE, false},
        {UINT64_C(0xfff0000000000000), FP_INFINITE, true},
        {UINT64_C(0x7ff8000000000001), FP_NAN, false},
        {UINT64_C(0xfff0000000000001), FP_NAN, true}
    };
    check_cases(Kind::F64, cases, sizeof(cases) / sizeof(cases[0]));
}

TEST(FloatClassifyCalls, RejectsNonFloatingOperandsAndNonIntegerResults)
{
    const Call calls[] = {float_signbit, float_isfinite, float_isnan,
        float_isinf, float_isnormal, float_fpclassify};
    for (const auto call : calls)
    {
        const auto bad_operand = call({Kind::I32, 0}, Kind::I32);
        EXPECT_FALSE(static_cast<bool>(bad_operand));
        EXPECT_EQ(bad_operand.error.code, ErrorCode::type);
        const auto bad_result = call({Kind::F32, 0}, Kind::F64);
        EXPECT_FALSE(static_cast<bool>(bad_result));
        EXPECT_EQ(bad_result.error.code, ErrorCode::type);
        const auto void_result = call({Kind::F64, 0}, Kind::Void);
        EXPECT_FALSE(static_cast<bool>(void_result));
        EXPECT_EQ(void_result.error.code, ErrorCode::type);
    }
}

TEST(FloatClassifyCalls, PreservesRequestedIntegerKind)
{
    const Scalar negative_zero{Kind::F64, UINT64_C(0x8000000000000000)};
    expect_integer(float_signbit(negative_zero, Kind::I1), Kind::I1, 1);
    expect_integer(float_isfinite(negative_zero, Kind::I32), Kind::I32, 1);
    expect_integer(float_isnormal(negative_zero, Kind::I32), Kind::I32, 0);
}

} // namespace
} } // namespace cxc::interpret

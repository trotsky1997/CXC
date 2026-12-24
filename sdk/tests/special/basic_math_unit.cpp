#include "cx/basic_math.hpp"

#include <stdint.h>

namespace {

bool failed = false;
void expect(bool condition) { failed = failed || !condition; }

template <typename T, typename Bits>
Bits bits_of(T value) {
    Bits bits;
    __builtin_memcpy(&bits, &value, sizeof(bits));
    return bits;
}

static double d(uint64_t bits) {
    double value;
    __builtin_memcpy(&value, &bits, sizeof(value));
    return value;
}

static float f(uint32_t bits) {
    float value;
    __builtin_memcpy(&value, &bits, sizeof(value));
    return value;
}

static void check_double() {
    double (*volatile p_fabs)(double) noexcept = &::fabs;
    double (*volatile p_copysign)(double, double) noexcept = &::copysign;
    double (*volatile p_trunc)(double) noexcept = &::trunc;
    double (*volatile p_floor)(double) noexcept = &::floor;
    double (*volatile p_ceil)(double) noexcept = &::ceil;
    double (*volatile p_round)(double) noexcept = &::round;

    volatile double input = -3.75;
    expect(p_fabs(input) == 3.75);
    expect(p_trunc(input) == -3.0);
    expect(p_floor(input) == -4.0);
    expect(p_ceil(input) == -3.0);
    expect(p_round(input) == -4.0);

    input = 2.5;
    expect(p_trunc(input) == 2.0);
    expect(p_floor(input) == 2.0);
    expect(p_ceil(input) == 3.0);
    expect(p_round(input) == 3.0);
    input = -2.5;
    expect(p_round(input) == -3.0);
    input = 0.5;
    expect(p_round(input) == 1.0);
    input = -0.5;
    expect(p_round(input) == -1.0);
    input = 0.499;
    expect(bits_of<double, uint64_t>(p_round(input)) == UINT64_C(0));
    input = -0.25;
    expect(bits_of<double, uint64_t>(p_trunc(input)) == UINT64_C(0x8000000000000000));
    expect(bits_of<double, uint64_t>(p_ceil(input)) == UINT64_C(0x8000000000000000));
    expect(bits_of<double, uint64_t>(p_floor(input)) == UINT64_C(0xbff0000000000000));

    expect(bits_of<double, uint64_t>(p_copysign(d(UINT64_C(0x7ff8000000001234)), -1.0)) ==
           UINT64_C(0xfff8000000001234));
    expect(bits_of<double, uint64_t>(p_fabs(d(UINT64_C(0xfff0000000000000)))) ==
           UINT64_C(0x7ff0000000000000));
    expect(bits_of<double, uint64_t>(p_trunc(d(UINT64_C(0x7ff0000000000000)))) ==
           UINT64_C(0x7ff0000000000000));
    expect(bits_of<double, uint64_t>(p_floor(d(UINT64_C(0xfff8000000001234)))) ==
           UINT64_C(0xfff8000000001234));
    expect(bits_of<double, uint64_t>(p_round(d(UINT64_C(0x8000000000000000)))) ==
           UINT64_C(0x8000000000000000));
}

static void check_float() {
    float (*volatile p_fabs)(float) noexcept = &::fabsf;
    float (*volatile p_copysign)(float, float) noexcept = &::copysignf;
    float (*volatile p_trunc)(float) noexcept = &::truncf;
    float (*volatile p_floor)(float) noexcept = &::floorf;
    float (*volatile p_ceil)(float) noexcept = &::ceilf;
    float (*volatile p_round)(float) noexcept = &::roundf;

    volatile float input = -3.75f;
    expect(p_fabs(input) == 3.75f);
    expect(p_trunc(input) == -3.0f);
    expect(p_floor(input) == -4.0f);
    expect(p_ceil(input) == -3.0f);
    expect(p_round(input) == -4.0f);
    input = 2.5f;
    expect(p_round(input) == 3.0f);
    input = -2.5f;
    expect(p_round(input) == -3.0f);
    input = 0.5f;
    expect(p_round(input) == 1.0f);
    input = -0.5f;
    expect(p_round(input) == -1.0f);
    input = -0.25f;
    expect(bits_of<float, uint32_t>(p_trunc(input)) == UINT32_C(0x80000000));
    expect(bits_of<float, uint32_t>(p_ceil(input)) == UINT32_C(0x80000000));
    expect(bits_of<float, uint32_t>(p_floor(input)) == UINT32_C(0xbf800000));
    expect(bits_of<float, uint32_t>(p_round(input)) == UINT32_C(0x80000000));

    expect(bits_of<float, uint32_t>(p_copysign(f(UINT32_C(0x7fc01234)), -1.0f)) ==
           UINT32_C(0xffc01234));
    expect(bits_of<float, uint32_t>(p_fabs(f(UINT32_C(0xff800000)))) ==
           UINT32_C(0x7f800000));
    expect(bits_of<float, uint32_t>(p_trunc(f(UINT32_C(0x7f800000)))) ==
           UINT32_C(0x7f800000));
    expect(bits_of<float, uint32_t>(p_floor(f(UINT32_C(0xffc01234)))) ==
           UINT32_C(0xffc01234));
    expect(bits_of<float, uint32_t>(p_round(f(UINT32_C(0x80000000)))) ==
           UINT32_C(0x80000000));
}

} // namespace

int main() {
    check_double();
    check_float();
    return failed ? 1 : 0;
}

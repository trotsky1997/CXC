#include "cx/basic_math.hpp"

#include <stdint.h>

namespace {

template <typename T, typename Bits, unsigned FractionBits, int ExponentBias>
struct Format {
    typedef Bits bits_type;
    static const unsigned fraction_bits = FractionBits;
    static const int exponent_bias = ExponentBias;
    static const Bits fraction_mask = (static_cast<Bits>(1) << FractionBits) - 1;
    // Exclude the sign in both binary32 (8 exponent bits) and binary64 (11).
    static const Bits exponent_mask = static_cast<Bits>(2 * ExponentBias + 1) << FractionBits;
    static const Bits sign_mask = static_cast<Bits>(1) << (sizeof(Bits) * 8 - 1);
};

template <typename T>
struct FormatFor;

template <>
struct FormatFor<double> : Format<double, uint64_t, 52, 1023> {};

template <>
struct FormatFor<float> : Format<float, uint32_t, 23, 127> {};

template <typename T, typename Bits>
static Bits to_bits(T value) noexcept {
    Bits bits;
    __builtin_memcpy(&bits, &value, sizeof(bits));
    return bits;
}

template <typename T, typename Bits>
static T from_bits(Bits bits) noexcept {
    T value;
    __builtin_memcpy(&value, &bits, sizeof(value));
    return value;
}

template <typename T, typename Bits>
static T absolute_value(T value) noexcept {
    typedef FormatFor<T> F;
    return from_bits<T, Bits>(to_bits<T, Bits>(value) & ~F::sign_mask);
}

template <typename T, typename Bits>
static T copy_sign(T magnitude, T sign) noexcept {
    typedef FormatFor<T> F;
    const Bits mag = to_bits<T, Bits>(magnitude) & ~F::sign_mask;
    const Bits sign_bits = to_bits<T, Bits>(sign) & F::sign_mask;
    return from_bits<T, Bits>(mag | sign_bits);
}

template <typename T, typename Bits>
static T truncate_value(T value) noexcept {
    typedef FormatFor<T> F;
    const Bits bits = to_bits<T, Bits>(value);
    const Bits exponent_field = (bits & F::exponent_mask) >> F::fraction_bits;
    const Bits all_ones = F::exponent_mask >> F::fraction_bits;

    // Preserve infinities and NaNs, including their payloads and sign.
    if (exponent_field == all_ones)
        return value;

    const int exponent = static_cast<int>(exponent_field) - F::exponent_bias;
    if (exponent < 0)
        return from_bits<T, Bits>(bits & F::sign_mask);
    if (static_cast<unsigned>(exponent) >= F::fraction_bits)
        return value;

    const unsigned fractional_count = F::fraction_bits - static_cast<unsigned>(exponent);
    const Bits fractional_mask = (static_cast<Bits>(1) << fractional_count) - 1;
    return from_bits<T, Bits>(bits & ~fractional_mask);
}

template <typename T, typename Bits>
static T floor_value(T value) noexcept {
    typedef FormatFor<T> F;
    const Bits bits = to_bits<T, Bits>(value);
    const Bits exponent_field = (bits & F::exponent_mask) >> F::fraction_bits;
    const Bits all_ones = F::exponent_mask >> F::fraction_bits;
    if (exponent_field == all_ones)
        return value;

    const T integral = truncate_value<T, Bits>(value);
    if ((bits & F::sign_mask) == 0 || to_bits<T, Bits>(integral) == bits)
        return integral;
    return integral - static_cast<T>(1);
}

template <typename T, typename Bits>
static T ceil_value(T value) noexcept {
    typedef FormatFor<T> F;
    const Bits bits = to_bits<T, Bits>(value);
    const Bits exponent_field = (bits & F::exponent_mask) >> F::fraction_bits;
    const Bits all_ones = F::exponent_mask >> F::fraction_bits;
    if (exponent_field == all_ones)
        return value;

    const T integral = truncate_value<T, Bits>(value);
    if ((bits & F::sign_mask) != 0 || to_bits<T, Bits>(integral) == bits)
        return integral;
    return integral + static_cast<T>(1);
}

template <typename T, typename Bits>
static T round_value(T value) noexcept {
    typedef FormatFor<T> F;
    const Bits bits = to_bits<T, Bits>(value);
    const Bits magnitude_bits = bits & ~F::sign_mask;
    const Bits exponent_field = (magnitude_bits & F::exponent_mask) >> F::fraction_bits;
    const Bits all_ones = F::exponent_mask >> F::fraction_bits;

    if (exponent_field == all_ones)
        return value;

    // Values below one half round to a zero with the input sign.
    if (exponent_field == 0 ||
        static_cast<int>(exponent_field) - F::exponent_bias < -1)
        return from_bits<T, Bits>(bits & F::sign_mask);

    // Every value in [0.5, 1) rounds to one, away from zero.
    if (static_cast<int>(exponent_field) - F::exponent_bias == -1)
        return copy_sign<T, Bits>(static_cast<T>(1), value);

    const int exponent = static_cast<int>(exponent_field) - F::exponent_bias;
    if (static_cast<unsigned>(exponent) >= F::fraction_bits)
        return value;

    const unsigned fractional_count = F::fraction_bits - static_cast<unsigned>(exponent);
    const Bits half_bit = static_cast<Bits>(1) << (fractional_count - 1);
    const Bits fractional_mask = (static_cast<Bits>(1) << fractional_count) - 1;
    const Bits integral_bits = magnitude_bits & ~fractional_mask;
    const bool at_least_half = (magnitude_bits & half_bit) != 0;
    T rounded = from_bits<T, Bits>(integral_bits);
    if (at_least_half)
        rounded += static_cast<T>(1);
    return copy_sign<T, Bits>(rounded, value);
}

} // namespace

extern "C" double fabs(double value) noexcept {
    return absolute_value<double, uint64_t>(value);
}

extern "C" float fabsf(float value) noexcept {
    return absolute_value<float, uint32_t>(value);
}

extern "C" double copysign(double magnitude, double sign) noexcept {
    return copy_sign<double, uint64_t>(magnitude, sign);
}

extern "C" float copysignf(float magnitude, float sign) noexcept {
    return copy_sign<float, uint32_t>(magnitude, sign);
}

extern "C" double trunc(double value) noexcept {
    return truncate_value<double, uint64_t>(value);
}

extern "C" float truncf(float value) noexcept {
    return truncate_value<float, uint32_t>(value);
}

extern "C" double floor(double value) noexcept {
    return floor_value<double, uint64_t>(value);
}

extern "C" float floorf(float value) noexcept {
    return floor_value<float, uint32_t>(value);
}

extern "C" double ceil(double value) noexcept {
    return ceil_value<double, uint64_t>(value);
}

extern "C" float ceilf(float value) noexcept {
    return ceil_value<float, uint32_t>(value);
}

extern "C" double round(double value) noexcept {
    return round_value<double, uint64_t>(value);
}

extern "C" float roundf(float value) noexcept {
    return round_value<float, uint32_t>(value);
}

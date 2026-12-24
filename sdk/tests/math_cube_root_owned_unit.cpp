// SPDX-License-Identifier: Apache-2.0
#include "cx/math_cube_root.hpp"
#include "cx/math_binary.hpp"

namespace {
using namespace cx::detail::math;

template<class T> T call_cbrt(T value) noexcept;
template<> double call_cbrt<double>(double value) noexcept { return cbrt(value); }
template<> float call_cbrt<float>(float value) noexcept { return cbrtf(value); }

template<class T> T abs_val(T value) noexcept {
    return from_bits<T>(to_bits(value) & ~sign<T>);
}

template<class T> bool check_exact_bits(T input, T expected) noexcept {
    return to_bits(call_cbrt(input)) == to_bits(expected);
}

template<class T> bool check_nan(T input) noexcept {
    const bits_t<T> out_bits = to_bits(call_cbrt(input));
    const bits_t<T> quiet_bit = hidden<T> >> 1;
    const bits_t<T> expected_sign = to_bits(input) & sign<T>;
    return is_nan<T>(out_bits & ~sign<T>) &&
           (out_bits & quiet_bit) == quiet_bit &&
           (out_bits & sign<T>) == expected_sign;
}

template<class T> bool check_fractional_tolerance(T input, double tol) noexcept {
    const bits_t<T> raw = to_bits(input);
    const bits_t<T> sign_bit = raw & sign<T>;
    const bits_t<T> magnitude = raw & ~sign<T>;

    bits_t<T> significand;
    int exponent;
    normalize<T>(magnitude, significand, exponent);

    int q = exponent / 3;
    int r = exponent % 3;
    if (r < 0) {
        r += 3;
        --q;
    }

    const double s = static_cast<double>(from_bits<T>(
        (bits_t<T>(r + binary<T>::bias) << binary<T>::fraction) |
        (significand & fraction_mask<T>)));

    const T result = call_cbrt(input);
    const bits_t<T> out_bits = to_bits(result);
    if ((out_bits & sign<T>) != sign_bit) return false;
    const bits_t<T> out_mag = out_bits & ~sign<T>;
    if (is_nan<T>(out_mag) || out_mag == infinity<T> || out_mag == 0) return false;

    const int out_exp = int(out_mag >> binary<T>::fraction);
    const int unscaled_exp = out_exp - q;
    if (unscaled_exp < binary<T>::bias - 1 || unscaled_exp > binary<T>::bias + 2) return false;

    const double ys = static_cast<double>(from_bits<T>(
        (bits_t<T>(unscaled_exp) << binary<T>::fraction) |
        (out_mag & fraction_mask<T>)));
    const double rel_err = abs_val((ys * ys * ys - s) / s);
    return rel_err <= tol;
}

template<class T> int run_type_suite(double tol) noexcept {
    using U = bits_t<T>;
    const T pos_zero = from_bits<T>(U(0));
    const T neg_zero = from_bits<T>(sign<T>);
    const T pos_inf = from_bits<T>(infinity<T>);
    const T neg_inf = from_bits<T>(sign<T> | infinity<T>);
    const T pos_qnan = from_bits<T>(infinity<T> | (hidden<T> >> 1) | U(0x15));
    const T neg_qnan = from_bits<T>(sign<T> | infinity<T> | (hidden<T> >> 1) | U(0x2a));
    const T pos_snan = from_bits<T>(infinity<T> | U(0x7));
    const T neg_snan = from_bits<T>(sign<T> | infinity<T> | U(0x9));

    if (!check_exact_bits(pos_zero, pos_zero)) return 1;
    if (!check_exact_bits(neg_zero, neg_zero)) return 2;
    if (!check_exact_bits(pos_inf, pos_inf)) return 3;
    if (!check_exact_bits(neg_inf, neg_inf)) return 4;
    if (!check_nan(pos_qnan)) return 5;
    if (!check_nan(neg_qnan)) return 6;
    if (!check_nan(pos_snan)) return 7;
    if (!check_nan(neg_snan)) return 8;

    const T exact_roots[] = {
        T(0.25), T(0.5), T(1.0), T(1.5), T(2.0), T(3.0), T(4.0), T(5.0),
        T(7.0), T(10.0), T(13.0), T(100.0), T(255.0),
    };
    for (T root : exact_roots) {
        const T cube = root * root * root;
        if (!check_exact_bits(cube, root)) return 10;
        if (!check_exact_bits(-cube, -root)) return 11;
    }

    const T non_exact[] = {
        T(0.1), T(-0.1), T(0.3), T(-0.3), T(2.0), T(-2.0),
        T(3.0), T(-3.0), T(7.5), T(-7.5), T(1234.5625), T(-1234.5625),
        from_bits<T>(U(1)),
        from_bits<T>(sign<T> | U(1)),
        from_bits<T>(hidden<T> - 1),
        from_bits<T>(sign<T> | (hidden<T> - 1)),
        from_bits<T>(hidden<T>),
        from_bits<T>(sign<T> | hidden<T>),
        from_bits<T>(infinity<T> - 1),
        from_bits<T>(sign<T> | (infinity<T> - 1)),
    };
    for (T x : non_exact) {
        if (!check_fractional_tolerance(x, tol)) return 20;
    }

    // Odd symmetry and monotonicity across exponent boundaries in [0.5, 16.0].
    T prev = call_cbrt(T(0.5));
    for (int i = 1; i <= 128; ++i) {
        const T x = T(0.5) + T(i) * T(0.125);
        const T y_pos = call_cbrt(x);
        const T y_neg = call_cbrt(-x);
        if (to_bits(y_neg) != (to_bits(y_pos) | sign<T>)) return 30;
        if (!(y_pos > prev)) return 31;
        if (!check_fractional_tolerance(x, tol)) return 32;
        prev = y_pos;
    }
    return 0;
}
}

int main() {
    const int float_status = run_type_suite<float>(2e-6);
    if (float_status != 0) return float_status;

    const int double_status = run_type_suite<double>(1e-14);
    if (double_status != 0) return 100 + double_status;

    // Float subnormal exact cubes: 2^-147 and 108 * 2^-149 = (1.5 * 2^-48)^3.
    const float f_sub_cube1 = from_bits<float>(u32(4));
    const float f_sub_root1 = from_bits<float>(u32(127 - 49) << 23);
    if (!check_exact_bits(f_sub_cube1, f_sub_root1)) return 201;
    if (!check_exact_bits(-f_sub_cube1, -f_sub_root1)) return 202;

    const float f_sub_cube2 = from_bits<float>(u32(108));
    const float f_sub_root2 = from_bits<float>((u32(127 - 48) << 23) | (u32(1) << 22));
    if (!check_exact_bits(f_sub_cube2, f_sub_root2)) return 203;
    if (!check_exact_bits(-f_sub_cube2, -f_sub_root2)) return 204;

    // Double subnormal exact cubes: 2^-1074 and (3087 * 2^-358)^3.
    const double d_sub_cube1 = from_bits<double>(u64(1));
    const double d_sub_root1 = from_bits<double>(u64(1023 - 358) << 52);
    if (!check_exact_bits(d_sub_cube1, d_sub_root1)) return 205;
    if (!check_exact_bits(-d_sub_cube1, -d_sub_root1)) return 206;

    const double d_sub_cube2 = from_bits<double>(u64(3087ULL * 3087ULL * 3087ULL));
    const double d_sub_root2 = 3087.0 * d_sub_root1;
    if (!check_exact_bits(d_sub_cube2, d_sub_root2)) return 207;
    if (!check_exact_bits(-d_sub_cube2, -d_sub_root2)) return 208;

    // Large exact double cube: (200000 * 2^300)^3.
    const double d_large_root = 200000.0 * from_bits<double>(u64(1023 + 300) << 52);
    const double d_large_cube = d_large_root * d_large_root * d_large_root;
    if (!check_exact_bits(d_large_cube, d_large_root)) return 209;
    if (!check_exact_bits(-d_large_cube, -d_large_root)) return 210;

    return 0;
}

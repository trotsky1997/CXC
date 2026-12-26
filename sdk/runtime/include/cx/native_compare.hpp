// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native compare requires -ffreestanding"
#endif

// Finite real strong comparison category. The Native frontend resolves
// these complete typed members for integral three-way expressions.
// Weak/partial categories (including floating unordered) are not
// supplied until their actual semantics and consumers are verified.
namespace cx::rt::native_compare_detail {
// A zero literal can initialize this private-tag pointer parameter;
// an arbitrary integral value cannot. No runtime integer conversion.
struct zero {
    constexpr zero(zero*) noexcept {}
};
}
namespace std {
class strong_ordering {
    signed char value_;
    explicit constexpr strong_ordering(signed char value) noexcept:value_(value) {}
public:
    static const strong_ordering less;
    static const strong_ordering equal;
    static const strong_ordering equivalent;
    static const strong_ordering greater;
    friend constexpr bool operator==(strong_ordering lhs,strong_ordering rhs) noexcept {
        return lhs.value_==rhs.value_;
    }
    friend constexpr bool operator==(strong_ordering lhs,cx::rt::native_compare_detail::zero) noexcept {
        return lhs.value_==0;
    }
    friend constexpr bool operator==(cx::rt::native_compare_detail::zero,strong_ordering rhs) noexcept {
        return rhs.value_==0;
    }
    friend constexpr bool operator<(strong_ordering lhs,cx::rt::native_compare_detail::zero) noexcept {
        return lhs.value_<0;
    }
    friend constexpr bool operator<=(strong_ordering lhs,cx::rt::native_compare_detail::zero) noexcept {
        return lhs.value_<=0;
    }
    friend constexpr bool operator>(strong_ordering lhs,cx::rt::native_compare_detail::zero) noexcept {
        return lhs.value_>0;
    }
    friend constexpr bool operator>=(strong_ordering lhs,cx::rt::native_compare_detail::zero) noexcept {
        return lhs.value_>=0;
    }
    friend constexpr bool operator<(cx::rt::native_compare_detail::zero,strong_ordering rhs) noexcept {
        return rhs.value_>0;
    }
    friend constexpr bool operator<=(cx::rt::native_compare_detail::zero,strong_ordering rhs) noexcept {
        return rhs.value_>=0;
    }
    friend constexpr bool operator>(cx::rt::native_compare_detail::zero,strong_ordering rhs) noexcept {
        return rhs.value_<0;
    }
    friend constexpr bool operator>=(cx::rt::native_compare_detail::zero,strong_ordering rhs) noexcept {
        return rhs.value_<=0;
    }
    friend constexpr strong_ordering operator<=>(strong_ordering lhs,cx::rt::native_compare_detail::zero) noexcept {
        return lhs;
    }
    friend constexpr strong_ordering operator<=>(cx::rt::native_compare_detail::zero,strong_ordering rhs) noexcept {
        return rhs.value_<0?greater:rhs.value_>0?less:equal;
    }
};
inline constexpr strong_ordering strong_ordering::less{-1};
inline constexpr strong_ordering strong_ordering::equal{0};
inline constexpr strong_ordering strong_ordering::equivalent{0};
inline constexpr strong_ordering strong_ordering::greater{1};
} // namespace std

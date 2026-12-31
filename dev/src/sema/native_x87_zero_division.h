// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "Native x87 zero-division primitive is only for the explicit Native branch"
#endif
#include <cmath>
static_assert(sizeof(long double)==16 && __LDBL_MANT_DIG__==64 && __LDBL_MAX_EXP__==16384);
namespace sema::detail {
// The exact selected Native Linux x87 special values, with the same
// representation and signed/NaN selection as the former numeric_limits
// branch. No floating division, libm or other long-double ABI fallback.
static inline bool native_x87_zero_division_special(const long double& left,const long double& right,
                                                    long double& result) noexcept {
    if(right!=0)return false;
    const long double infinity=__builtin_huge_vall();
    result=std::isnan(left) ? left
        : left==0 ? __builtin_nanl("")
        : std::signbit(left)!=std::signbit(right) ? -infinity : infinity;
    return true;
}
} // namespace sema::detail

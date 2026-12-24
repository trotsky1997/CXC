// SPDX-License-Identifier: Apache-2.0
#pragma once
#include_next <math.h>
#if defined(__cplusplus) && !__STDC_HOSTED__
#include <cx/basic_math.hpp>
#include <cx/math_minmax.hpp>
#include <cx/math_fdim.hpp>
#include <cx/math_scale.hpp>
#include <cx/math_remainder.hpp>
#include <cx/math_sqrt.hpp>
#include <cx/math_next.hpp>
#include <cx/math_nexttoward.hpp>
#include <cx/math_ilogb.hpp>
#include <cx/math_exp.hpp>
#include <cx/math_log.hpp>
#include <cx/math_trig.hpp>
#include <cx/math_geometry.hpp>
#include <cx/math_inverse.hpp>
#include <cx/math_remquo.hpp>
#include <cx/math_near_zero.hpp>
#include <cx/math_cube_root.hpp>
#include <cx/math_error_functions.hpp>
#include <cx/math_scale_long.hpp>
#include <cx/math_hyperbolic.hpp>
#include <cx/math_inverse_hyperbolic.hpp>
#include <cx/math_log10.hpp>
#include <cx/math_roundeven.hpp>
#undef math_errhandling
#define math_errhandling MATH_ERRNO
#undef FP_ILOGB0
#undef FP_ILOGBNAN
#define FP_ILOGB0 (-__INT_MAX__ - 1)
#define FP_ILOGBNAN (-__INT_MAX__ - 1)

#endif
#if !defined(__cplusplus) && !__STDC_HOSTED__
#include <cx/math_fdim.hpp>
#include <cx/math_nexttoward.hpp>
#include <cx/math_ilogb.hpp>
#include <cx/math_hyperbolic.hpp>
#include <cx/math_inverse_hyperbolic.hpp>
#include <cx/math_log10.hpp>
#include <cx/math_roundeven.hpp>
#endif

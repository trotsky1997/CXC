// SPDX-License-Identifier: Apache-2.0
#pragma once
#include_next <uchar.h>
#if !__STDC_HOSTED__
#include <cx/utf16_scalar_conversion.hpp>
#endif
#if defined(__cplusplus) && !__STDC_HOSTED__
#include <cx/utf32.hpp>
#endif

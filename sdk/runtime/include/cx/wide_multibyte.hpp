// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "wchar.hpp"

/* Native UTF-8 multibyte conversions use the target's mbstate_t and wchar_t.
   A zero-initialized mbstate_t represents the initial conversion state.
   The native declarations are provided by <wchar.h>. */
typedef mbstate_t cx_wide_multibyte_state;

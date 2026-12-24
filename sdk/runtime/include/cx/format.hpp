// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/format.hpp is the freestanding formatter; use <format> when hosted"
#endif

// <print>, <format> and the std module share one parser and one definition of
// the public formatting templates. This also retains the native decimal/UTF-8
// formatting path instead of introducing a second incompatible formatter.
#include "print.hpp"

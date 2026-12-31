// SPDX-License-Identifier: Apache-2.0
#pragma once
// Full finite range for Native binary32, binary64 and x87, nearest-even.
// The older bounded C-profile symbols and its checked pair are separate.
extern "C" double cx_native_sin(double) noexcept;
extern "C" float cx_native_sinf(float) noexcept;
extern "C" long double cx_native_sinl(long double) noexcept;
extern "C" double cx_native_cos(double) noexcept;
extern "C" float cx_native_cosf(float) noexcept;
extern "C" long double cx_native_cosl(long double) noexcept;

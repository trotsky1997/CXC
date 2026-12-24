// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cwchar>

// Bounded wide code-unit length, independent of wchar_t width and locale.
extern "C" __SIZE_TYPE__ cx_wcsnlen(const wchar_t* text, __SIZE_TYPE__ limit) noexcept;

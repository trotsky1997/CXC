// SPDX-License-Identifier: Apache-2.0
#pragma once

// Native C exports. Counts are in wchar_t code units.
extern "C" wchar_t* wcstok(wchar_t* text, const wchar_t* delimiters, wchar_t** state);
extern "C" wchar_t* wcspbrk(const wchar_t* text, const wchar_t* accept);
extern "C" wchar_t* wcsncat(wchar_t* destination, const wchar_t* source, __SIZE_TYPE__ count);

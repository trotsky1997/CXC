// SPDX-License-Identifier: Apache-2.0
#pragma once

#ifdef __cplusplus
extern "C" {
char* strdup(const char* source) noexcept;
char* strndup(const char* source, __SIZE_TYPE__ n) noexcept;
}
#else
char* strdup(const char* source);
char* strndup(const char* source, __SIZE_TYPE__ n);
#endif

// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// cxlib's initial C collation locale descriptor. It is an immutable descriptor,
// not a system locale handle.
typedef struct cx_locale {
	unsigned long long _cx_collation_tag;
} cx_locale_t;

// Returns the immutable locale descriptor used by cxlib's initial C locale.
const cx_locale_t* cx_c_locale(void) noexcept;

// C-locale bytewise collation helpers. The locale argument must be cx_c_locale().
int cx_strcoll_l(const char*, const char*, const cx_locale_t*) noexcept;
size_t cx_strxfrm_l(char*, const char*, size_t, const cx_locale_t*) noexcept;

// Initial C-locale collation entry points. These do not change the active locale.
int strcoll(const char*, const char*) noexcept;
size_t strxfrm(char*, const char*, size_t) noexcept;

#ifdef __cplusplus
}
#endif

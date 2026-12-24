// SPDX-License-Identifier: Apache-2.0
#pragma once

// Copy cxlib error text into caller-owned storage.
// Returns 0 on success, CX_EINVAL for an unknown error or an invalid buffer,
// and CX_ERANGE when the buffer is too small. A nonempty valid buffer is
// always NUL-terminated, including on truncation. Unknown errors copy the
// native "Unknown error" text when space permits.
extern "C" int cx_strerror_r(int error_number, char* buffer, __SIZE_TYPE__ size) noexcept;

#if !__STDC_HOSTED__
// Write the calling thread's cxlib error to native stderr.
extern "C" void cx_perror(const char* prefix) noexcept;
extern "C" void perror(const char* prefix) noexcept;
#endif

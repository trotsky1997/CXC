// SPDX-License-Identifier: Apache-2.0
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// Returns nullptr for an invalid or absent name. Returned storage remains
// valid for the lifetime of the initial process environment (Linux) or for
// the next successful getenv call on the same thread (Windows).
char* getenv(const char* name) noexcept;

#if defined(__linux__) && defined(__x86_64__)
// Called by the freestanding executable entry before application startup.
void cx_environment_init(char** envp) noexcept;
#endif

#ifdef __cplusplus
}
#endif

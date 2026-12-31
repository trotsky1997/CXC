// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__ || !defined(__linux__) || !defined(__x86_64__) || !defined(__CX_NATIVE_SYSTEM_ABI__)
#error "requires explicit Native Linux x86-64 system ABI"
#endif
#define RTLD_LOCAL 0
#define RTLD_NOW 2
extern "C" {
void* dlopen(const char*,int) noexcept;
void* dlsym(void*,const char*) noexcept;
int dlclose(void*) noexcept;
}

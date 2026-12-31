// SPDX-License-Identifier: Apache-2.0
#pragma once
#if !defined(__linux__) || !defined(__x86_64__) || __STDC_HOSTED__
#error "selected Native worker contract requires Linux x64 freestanding"
#endif

// Narrow real joinable worker ownership boundary. Launch failure leaves
// no worker/handle; successful handles are consumed only by successful
// join. Entry and argument must remain valid until join. No detached
// workers, generic standard thread facade, stop token or host fallback.
extern "C" {
void* cxcrt_allocate(__SIZE_TYPE__,__SIZE_TYPE__) noexcept;
void cxcrt_deallocate(void*) noexcept;
#if defined(__CX_NATIVE_SYSTEM_ABI__)
}
#include <cx/native_system_worker.hpp>
#else
void* cxcrt_launch(void (*)(void*),void*,__SIZE_TYPE__) noexcept;
bool cxcrt_join(void*) noexcept;
unsigned cxcrt_thread_id() noexcept;
unsigned cxcrt_hardware_concurrency() noexcept;
void cxcrt_thread_yield() noexcept;
}
#endif

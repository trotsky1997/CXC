// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native allocation API requires -ffreestanding"
#endif
// Same selected freestanding-cstdlib physical provider. Declares only
// the existing two allocation lifecycle operations; no raw-pointer
// safety or arbitrary source/allocator admission.
extern "C" void* malloc(__SIZE_TYPE__) noexcept;
extern "C" void free(void*) noexcept;
namespace std {using ::malloc,::free;}

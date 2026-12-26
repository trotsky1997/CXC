// SPDX-License-Identifier: Apache-2.0
#pragma once
namespace cx::rt {
// The supported standalone x86-64 host uses a signed 64-bit ptrdiff_t.
// The allocator normalizes its payload size to at least one byte before
// this call, so zero is an unambiguous refusal for that actual caller.
static inline __SIZE_TYPE__ checked_allocation_extent(__SIZE_TYPE__ size, __SIZE_TYPE__ overhead) noexcept {
    if (size > 9223372036854775807ul || overhead > 9223372036854775807ul - size) return 0ul;
    return size + overhead;
}
}

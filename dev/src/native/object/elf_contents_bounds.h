// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "../../support/scalar_u64_order.h"

namespace native::object {
// Actual AssemblyWriter offsets and sentinels are unsigned 64-bit values.
static inline uint64_t elf_string_start(uint64_t at,uint64_t offset) noexcept {
    return cxc::support::maximum_u64(at,offset);
}
static inline uint64_t elf_definition_end(uint64_t definition,uint64_t section_size) noexcept {
    return cxc::support::minimum_u64(definition,section_size);
}
static inline uint64_t elf_string_limit(uint64_t definition,uint64_t end,
                                       uint64_t fragment,uint64_t label) noexcept {
    return cxc::support::minimum_u64(cxc::support::minimum_u64(definition,end),
                                      cxc::support::minimum_u64(fragment,label));
}
}

// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "native/object/native_strict_machine.h"
#include <cstdint>
#include <string>
namespace native {
struct NativeAllocationMachineIdentity {
    MachineFunctionRange range;
    std::uint32_t allocation_symbol=UINT32_MAX,release_symbol=UINT32_MAX;
    std::uint64_t extent=0;
};
struct NativeAllocationMachineResult {
    std::string unsupported;
    std::size_t instructions=0,bytes=0,relocations=0,branches=0;
    bool covered() const noexcept {return unsupported.empty()&&bytes==47&&relocations==2;}
};
// Relocatable-byte/ABI shape only. The caller must match the supplied
// exact object-symbol IDs to the typed source and LowIR identities.
// These unresolved relocations MUST be bound to the selected provider
// by a subsequent verified link before a final Strict result.
NativeAllocationMachineResult check_native_allocation_machine(
    const object::ObjectFile&,const NativeAllocationMachineIdentity&);
}

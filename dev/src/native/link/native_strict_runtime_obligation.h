// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "native/object/native_strict_allocation_machine.h"
#include "native/object/object_file.h"
#include <cstdint>
#include <string>
#include <vector>
namespace native::link {

// The driver must supply the actual appended object interval from
// read_link_input on the validated/pinned selected cstdlib archive.
// No external caller-supplied archive path or member count grants proof.
struct NativeAllocationInputObligation {
    std::uint32_t caller=UINT32_MAX,selected_begin=UINT32_MAX,selected_end=UINT32_MAX;
    std::string selected_archive;
    // Actual pinned stdio archive append interval. Absent only for the
    // earlier isolated partial input unit; complete link requires it.
    std::uint32_t runtime_begin=UINT32_MAX,runtime_end=UINT32_MAX;
    std::string runtime_archive;
    NativeAllocationMachineIdentity machine;
};
struct NativeAllocationProviderBinding {
    std::string unsupported;
    std::uint32_t provider=UINT32_MAX,allocate=UINT32_MAX,release=UINT32_MAX;
    std::uint32_t runtime_allocate_import=UINT32_MAX,runtime_release_import=UINT32_MAX;
    std::uint32_t runtime=UINT32_MAX,runtime_allocate=UINT32_MAX,runtime_release=UINT32_MAX,
        runtime_size=UINT32_MAX;
    std::size_t symbol_checks=0,runtime_relocation_checks=0;
    bool covered() const noexcept {return unsupported.empty()&&provider!=UINT32_MAX;}
};

// Bind the actual pre-link input identities to the one actual selected
// alloc.obj member. This does not prove final linker resolution or a
// finalized accepted Strict image.
NativeAllocationProviderBinding bind_native_allocation_provider(
    const std::vector<object::ObjectFile>&,const NativeAllocationInputObligation&);

// Called only after actual linker resolution and copy. The caller
// separately checks actual selected strong definition object/symbol
// IDs and site identity, then verifies the exact serialized image field.
bool native_allocation_relative_call_target(const std::uint8_t* field,std::size_t bytes,
    std::uint64_t place,std::uint64_t target) noexcept;
}

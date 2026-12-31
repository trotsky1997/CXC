// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "native_strict_allocation_machine.h"
#include "native/object/object_file.h"
#include <cstdint>
#include <string>
namespace native {

// Nonloaded runtime-obligation metadata is correlation evidence only.
// Never trust serialized symbol/table indices, or treat this record as
// a final Strict proof. Link revalidates actual bytes and derives IDs.
struct NativeRuntimeAllocationRecord {
    std::uint32_t lowir_correlation=UINT32_MAX;
    std::string function,section;
    std::uint64_t offset=0,size=0,extent=0;
    std::uint8_t binding=0,visibility=0;
};
inline constexpr const char* native_runtime_obligation_section=".cxc.runtime.obligations";
bool append_native_runtime_allocation_record(object::ObjectFile&,const NativeAllocationMachineIdentity&,std::string&);
enum class NativeRuntimeRecordStatus { absent,invalid,physical_candidate };
struct NativeRuntimeRecordResult {
    NativeRuntimeRecordStatus status=NativeRuntimeRecordStatus::absent;
    NativeRuntimeAllocationRecord record;
    NativeAllocationMachineIdentity machine;
    std::string error;
};
NativeRuntimeRecordResult read_native_runtime_allocation_record(const object::ObjectFile&);
}

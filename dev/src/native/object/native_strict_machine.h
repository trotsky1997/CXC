// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "native/object/native_strict_abi.h"
#include <unordered_set>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
namespace native {
namespace object { struct ObjectFile; }
struct NativeAllocationMachineIdentity;
struct MachineFunctionRange {
    uint32_t lowir_symbol=UINT32_MAX, object_symbol=UINT32_MAX, section=0;
    uint64_t offset=0,size=0;
    // Always populated (even for a leaf) by Strict object compilation.
    // Standalone structural observations have no validated MIR owner.
    NativeStrictTransferPlan transfers{};
};
struct NativeStrictTlsMachineAccess {
    uint32_t function,object_symbol;bool unsigned_value;std::size_t reads,writes;
};
struct NativeStrictMachineResult {
    std::string unsupported;
    uint32_t object_symbol=UINT32_MAX;
    uint64_t offset=0;
    std::size_t functions=0,instructions=0,code_bytes=0,branch_checks=0;
    std::size_t relocation_checks=0,section_checks=0,symbol_checks=0,tls_relocation_checks=0;
    std::size_t transfer_plan_checks=0,direct_transfer_checks=0;
    std::size_t pair_entries=0,pair_arguments=0,pair_results=0,pair_returns=0,pair_copies=0;
    // Embedded switch data and trap padding are checked separately from
    // executable instructions and are never counted as code bytes.
    std::size_t arithmetic_functions=0,aggregate_entries=0,aggregate_calls=0;
    std::size_t word_outputs=0,pair_outputs=0,output_copies=0,output_stores=0;
    std::size_t unsigned_divisions=0,left_shifts=0,right_shifts=0;
    std::size_t jump_tables=0,table_entries=0,table_padding_bytes=0;
    bool supported() const {return unsupported.empty();}
};
NativeStrictMachineResult ValidateNativeStrictMachine(const object::ObjectFile&,
                                                       const std::vector<MachineFunctionRange>&,
                                                       const std::unordered_set<uint32_t>* division_symbols=nullptr,
                                                       const std::vector<NativeStrictTlsMachineAccess>* tls=nullptr,
                                                       const NativeAllocationMachineIdentity* allocation=nullptr);
}

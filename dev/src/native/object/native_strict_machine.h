// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <unordered_set>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
namespace native {
namespace object { struct ObjectFile; }
struct MachineFunctionRange {
    uint32_t lowir_symbol=UINT32_MAX, object_symbol=UINT32_MAX, section=0;
    uint64_t offset=0,size=0;
};
struct NativeStrictMachineResult {
    std::string unsupported;
    uint32_t object_symbol=UINT32_MAX;
    uint64_t offset=0;
    std::size_t functions=0,instructions=0,code_bytes=0,branch_checks=0;
    std::size_t relocation_checks=0,section_checks=0,symbol_checks=0;
    bool supported() const {return unsupported.empty();}
};
NativeStrictMachineResult ValidateNativeStrictMachine(const object::ObjectFile&,
                                                       const std::vector<MachineFunctionRange>&,
                                                       const std::unordered_set<uint32_t>* division_symbols=nullptr);
}

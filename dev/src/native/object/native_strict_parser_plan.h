// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "native/object/native_strict_machine.h"
namespace native {
// Role values are stable in the external physical proof. A parser
// occurrence is keyed by its position, not by the spelling of a symbol.
enum class ParserPhase : uint8_t {
    Prefix=0,Deployment=1,Choice=2,Kernel=3,VendorPrefix=4,VendorLoop=5,VendorTail=6
};
enum class ParserOffset : uint8_t { Zero=0,Prefix=1,Vendor=2 };
struct ParserTest {
    ParserPhase phase=ParserPhase::Prefix;
    ParserOffset offset_mode=ParserOffset::Zero;
    // Exactly one source. Object indices refer to the final object,
    // never to the LowIR namespace. Repeated literals may share an id.
    uint32_t word_object=UINT32_MAX,enum_value=UINT32_MAX;
    bool exact=false,group_end=false;
    // Only Deployment and Choice carry a result, including all rows
    // inside a group. Only Prefix rows carry a positive prefix length.
    uint32_t result=UINT32_MAX,prefix_length=0;
};
struct NativeStrictParserMachinePlan {
    // LowIR symbol indices. All seven must have one final machine range.
    uint32_t data=UINT32_MAX,size=UINT32_MAX,storage_data=UINT32_MAX,storage_size=UINT32_MAX;
    uint32_t spelling=UINT32_MAX,matches=UINT32_MAX,parse=UINT32_MAX;
    uint32_t heap_offset=UINT32_MAX,size_offset=UINT32_MAX,local_offset=UINT32_MAX;
    uint32_t vendor_start=UINT32_MAX,separator=UINT32_MAX,linux_result=UINT32_MAX;
    // Each spelling index from zero through max, then default. Every
    // entry is a final object symbol for a verified read-only C string.
    std::vector<uint32_t> spelling_literals;
    std::vector<ParserTest> tests;
};
NativeStrictMachineResult ValidateNativeStrictParserMachine(const object::ObjectFile&,
    const std::vector<MachineFunctionRange>&,const NativeStrictParserMachinePlan&);
}

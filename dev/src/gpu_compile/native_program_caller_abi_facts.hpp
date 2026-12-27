// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "lowir/program.h"
#include "gpu_compile/native_program_caller_control_facts.hpp"
#include "gpu_compile/native_program_scoped_lifetime_facts.hpp"
#include <array>
namespace cxc { namespace gpu_compile {
// Exact observed first parameter metadata, not a generic pointer rule.
struct NativeProgramCallerAbiFirstParameter {
    unsigned pointer_bytes=0,pass=0,alias=0,classes=0;
    uint64_t object_bytes=0;
    bool default_shape=false;
};
// AggregateShape equality deliberately omits the reserved byte. The
// selected ABI boundary requires both default semantic shape and zero
// reserved metadata, as the existing generic Strict validator does.
inline bool native_program_caller_default_shape(const ir_model::AggregateShape& shape) {
    return shape==ir_model::AggregateShape{}&&!shape.reserved;
}
inline NativeProgramCallerAbiFirstParameter observe_native_program_caller_first_parameter(const lowir::Parameter& p) {
    return {p.type.is_pointer()?p.type.pointer_bytes():0u,unsigned(p.pass),unsigned(p.alias),
        unsigned(p.classes),p.object_bytes,native_program_caller_default_shape(p.shape)};
}
inline const char* check_native_program_caller_first_parameter(const lowir::Parameter& p,lowir::Type ptr,bool provider) {
    if(ptr!=lowir::Type::pointer(8)||p.type!=ptr)return "actual first parameter pointer type";
    if(p.classes)return "actual first parameter classes";
    if(!native_program_caller_default_shape(p.shape))return "actual first parameter shape";
    if(p.pass!=(provider?ir_model::PPM_INDIRECT_RESULT:ir_model::PPM_DIRECT))return "actual first parameter pass";
    if(p.alias!=(provider?ir_model::PALM_EXCLUSIVE_RESULT:ir_model::PALM_DEFAULT))return "actual first parameter alias";
    // The selected const member's actual implicit object is a direct ptr8
    // with the completed owner extent, not an unsized pointer.
    if(p.object_bytes!=24)return provider?"actual provider first parameter extent":"actual tag first parameter extent";
    return nullptr;
}
// Numeric same-Program preopt seal; no semantic pointers or report JSON.
struct NativeProgramCallerAbiSite {
    lowir::SlotId slot=lowir::kNoId;
    lowir::SymbolId callee=lowir::kNoId;
    lowir::InstId call=lowir::kNoId;
    lowir::SignatureId signature=lowir::kNoId;
    lowir::TempId address=lowir::kNoId,result=lowir::kNoId;
    bool provider=false;
    uint64_t value=0;
    NativeProgramCallerAbiFirstParameter first_parameter;
    struct ReadFootprint {uint64_t offset=0;unsigned width=0;};
    unsigned read_count=0;
    std::array<ReadFootprint,2> reads{};
};
// Typed reusable same-Program provider machine predicate input. Numeric
// source-backed closure and actual Store/Return identities only.
struct NativeProgramProviderMachineRow {
    lowir::SymbolId symbol=lowir::kNoId;
    lowir::InstId returned=lowir::kNoId,last_store=lowir::kNoId;
    bool error=false;
    uint64_t enum_bits=0;
    unsigned stores=0,destructors=0;
};
struct NativeProgramProviderMachineSeal {
    const char* error="no-provider-machine-seal";
    std::array<NativeProgramProviderMachineRow,3> rows{};
    unsigned providers=0,stores=0,destructors=0;
    bool observed()const{return error==nullptr;}
};
struct NativeProgramProviderMachineObservation {
    const char* error="no-provider-machine-seal";
    unsigned functions=0,instructions=0,bytes=0,stores=0,returns=0,
        destructors=0,caller_relocations=0,definitions=0,echoes=0;
    bool observed()const{return error==nullptr;}
};
struct NativeProgramLayoutSeal {
    const char* error="no-provider-layout-source";
    lowir::SymbolId symbol=lowir::kNoId;
    std::array<uint64_t,6> values{};
    unsigned queries=0,items=0,bytes=0,alignment=0;
    bool observed()const{return error==nullptr;}
};
struct NativeProgramDecodedFunctionIdentity {
    uint32_t symbol=UINT32_MAX,placed=UINT32_MAX,decoded=UINT32_MAX;
};
struct NativeProgramLayoutElfObservation {
    std::string error="no-provider-layout-source";
    uint32_t placed_object_symbol=UINT32_MAX,decoded_object_symbol=UINT32_MAX;
    unsigned placed_items=0,placed_bytes=0,placed_alignment=0,decoded_items=0,decoded_bytes=0,decoded_alignment=0,
        roundtrips=0,group_checks=0,decoded_functions=0;
    uint64_t elf_bytes=0;
    std::array<NativeProgramDecodedFunctionIdentity,5> decoded_rows{};
    // Actual same-object roundtrip bytes retained, not a publication flag.
    bool exact_image_retained=false,image_reused=false;
    bool observed()const{return error.empty();}
};
struct NativeProgramCallerAbiSeal {
    const char* error="prerequisite";
    // Set only at the actual source/normal-effect selected report boundary.
    bool formal_attempted=false;
    lowir::SymbolId caller=lowir::kNoId;
    unsigned count=0;
    std::array<NativeProgramCallerAbiSite,8> sites{};
    NativeProgramCallerAbiSite failed_first_parameter;
    NativeProgramCallerControlSeal control;
    NativeProgramProviderMachineSeal provider_machine;
    NativeProgramLayoutSeal layout;
    NativeProgramScopedLifetimeSeal scoped_lifetime;
    bool observed()const{return error==nullptr;}
};
struct NativeProgramSelectedAbiRow {
    NativeProgramCallerAbiSite site;
    uint32_t mir_instruction=UINT32_MAX,argument_mask=0,stack_bytes=0;
    unsigned return_type=0,return_register=0,return_parts=0;
};
struct NativeProgramPhysicalAbiOwner {
    lowir::SlotId slot=lowir::kNoId;
    int32_t frame_offset=0;
    uint64_t provider_call_offset=0,tag_call_offset=0;
    unsigned reads=0;
};
enum class NativeProgramEntryRole:uint8_t { none,provider,tag,caller };
struct NativeProgramEntryParam {
    unsigned type=0,width=0,reg=255,pass=0,alias=0;
    uint64_t object_bytes=0;
    int32_t stack=0;
};
struct NativeProgramEntryAbiRow {
    const char* error="no-entry-abi";
    NativeProgramEntryRole role=NativeProgramEntryRole::none;
    lowir::SymbolId symbol=lowir::kNoId;
    lowir::SignatureId signature=lowir::kNoId;
    unsigned linkage=0,binding=0,visibility=0,unwind=0,parameters=0,return_type=0,return_parts=0,return_register=255;
    std::array<NativeProgramEntryParam,2> params{};
    unsigned frame_bytes=0,preserve_mask=0,returns=0,direct_calls=0,mir_instructions=0;
    bool omit_frame_pointer=false,hidden_result_echo=false;
    uint32_t placed_symbol=UINT32_MAX,decoded_symbol=UINT32_MAX,section=0;
    uint64_t offset=0,size=0;
    bool observed()const{return error==nullptr;}
};
struct NativeProgramEntryAbiCollection {
    const char* error="no-entry-abi";
    unsigned attempts=0;
    std::array<NativeProgramEntryAbiRow,5> rows{};
};
struct NativeProgramEntryAbiObservation {
    const char* error="no-entry-abi";
    unsigned attempts=0,definitions=0,parameters=0,returns=0,direct_calls=0,mir_instructions=0,
        placed_decoded=0,hidden_result_echo_unproved=0,hidden_result_echo_observed=0;
    std::array<NativeProgramEntryAbiRow,5> rows{};
    bool observed()const{return error==nullptr;}
};
// Joined actual target ABI for the fixed closed Program, not a generic
// SysV classifier or an external receipt authority.
struct NativeProgramTargetAbiCall {
    lowir::InstId call=lowir::kNoId;
    lowir::SymbolId callee=lowir::kNoId;
    lowir::SignatureId signature=lowir::kNoId;
    lowir::SlotId slot=lowir::kNoId;
    uint32_t mir_instruction=UINT32_MAX,placed=UINT32_MAX,decoded=UINT32_MAX;
    uint64_t offset=0;
    unsigned argument_mask=0,stack_bytes=0,physical_return_register=255;
    bool provider=false,stack_aligned=false;
};
struct NativeProgramTargetAbiObservation {
    const char* error="no-target-abi";
    lowir::SymbolId caller=lowir::kNoId;
    unsigned definitions=0,parameters=0,returns=0,calls=0,register_arguments=0,
        aligned_calls=0,preserved_frames=0,echoes=0,symbol_identities=0,decoded_identities=0;
    std::array<NativeProgramTargetAbiCall,8> rows{};
    bool observed()const{return error==nullptr&&caller!=lowir::kNoId;}
};
struct NativeProgramPhysicalAbiObservation {
    std::string error="no-selected-caller";
    unsigned generic_functions=0,generic_instructions=0,generic_bytes=0,generic_branches=0,generic_relocations=0;
    unsigned frame_bytes=0,owners=0,calls=0,register_arguments=0,stack_arguments=0,reads=0,tag_tests=0;
    unsigned caller_bytes=0,caller_instructions=0,tag_bytes=0,tag_instructions=0,call_relocations=0;
    std::array<NativeProgramPhysicalAbiOwner,4> slots{};
    NativeProgramCallerControlObservation control;
    NativeProgramProviderMachineObservation provider_machine;
    NativeProgramLayoutElfObservation layout_elf;
    NativeProgramEntryAbiObservation entry_abi;
    NativeProgramTargetAbiObservation target_abi;
    bool observed()const{return error.empty();}
};
struct NativeProgramSelectedAbiObservation {
    const char* error="no-sealed-caller";
    lowir::SymbolId caller=lowir::kNoId;
    unsigned calls=0,provider_calls=0,tag_calls=0,register_arguments=0,stack_bytes=0;
    std::array<NativeProgramSelectedAbiRow,8> rows{};
    bool observed()const{return error==nullptr;}
};
} }

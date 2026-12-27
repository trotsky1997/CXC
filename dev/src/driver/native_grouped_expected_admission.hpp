// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "driver/native_grouped_expected_ownership.hpp"
#include "native/object/native_program_candidate_machine.hpp"
#include "native/object/object_compiler.h"
#include "sema/native_strict_grouped_expected_declarations.h"
namespace driver {
using cxc::gpu_compile::NativeProgramSourceRole;
// Only the actual source checker insertion ranges are eligible to be
// discharged. The positional record never comes from a diagnostic string.
class NativeProgramGroupedPending {
    const lowir::Program* program_=nullptr;
    NativeProgramSourceRole role_=NativeProgramSourceRole::none;
    unsigned unit_=UINT32_MAX,mask_=0,first_=0,count_=0;
public:
    static NativeProgramGroupedPending provider(
        const cxc::gpu_compile::NativeProgramSourceUnitCapture& capture,
        const sema::NativeStrictGroupedProviderSourceObservation& source,
        std::size_t first,std::size_t total) {
        NativeProgramGroupedPending out;
        if(!capture.observed()||!capture.program||capture.unit||
           capture.role!=NativeProgramSourceRole::provider||first||total!=4||
           !source.pending_only(total-first))return out;
        out.program_=capture.program;out.role_=capture.role;out.unit_=capture.unit;
        out.mask_=source.pending_mask;out.first_=0;out.count_=source.pending_rows;
        return out;
    }
    static NativeProgramGroupedPending caller(
        const cxc::gpu_compile::NativeProgramSourceUnitCapture& capture,
        const sema::NativeStrictGroupedCallerSourceObservation& source,
        std::size_t first,std::size_t total) {
        NativeProgramGroupedPending out;
        if(!capture.observed()||!capture.program||capture.unit!=1||
           capture.role!=NativeProgramSourceRole::caller||first!=4||total!=7||
           !source.pending_only(total-first))return out;
        out.program_=capture.program;out.role_=capture.role;out.unit_=capture.unit;
        out.mask_=source.pending_mask;out.first_=4;out.count_=source.pending_rows;
        return out;
    }
    bool matches(const lowir::Program& p,const cxc::gpu_compile::NativeProgramSourceUnitCapture& cap,
                 unsigned unit)const {
        return unit<2&&program_==&p&&cap.program==&p&&cap.observed()&&
            unit_==unit&&cap.unit==unit&&cap.role==role_&&
            role_==(unit?NativeProgramSourceRole::caller:NativeProgramSourceRole::provider)&&
            mask_==(unit?7u:15u)&&first_==(unit?4u:0u)&&count_==(unit?3u:4u);
    }
};
// Filled only by the actual evaluator on its successful exact roundtrip.
// Neither names nor extent alone establish the same-live image identity.
struct NativeProgramPhysicalScopeIdentity {
    const lowir::Program* program=nullptr;
    const native::object::ObjectFile* object=nullptr;
    const std::vector<uint8_t>* image=nullptr;
    const uint8_t* data=nullptr;
    std::size_t bytes=0;
    bool matches(const lowir::Program& p,const native::object::ObjectFile& o,
                 const std::vector<uint8_t>& retained)const {
        return program==&p&&object==&o&&image==&retained&&data==retained.data()&&
            bytes==retained.size()&&bytes!=0;
    }
};
// Bind all source/body identities before builder finish can release bodies.
// This incomplete value cannot serialize acceptance. Only seal() below
// joins the actual same-live physical result and exact image.
class NativeProgramGroupedFinalInput {
    friend class NativeProgramGroupedOwnership;
    const lowir::Program* program_=nullptr;
    const cxc::gpu_compile::NativeProgramCallerAbiSeal* seal_=nullptr;
    NativeProgramGroupedOwnership value_;
    const char* error_="no-grouped-final-input";
public:
    bool observed()const{return error_==nullptr;}
    const char* error()const{return error_;}
    static NativeProgramGroupedFinalInput bind(const lowir::Program& p,
            const std::array<cxc::gpu_compile::NativeProgramSourceUnitCapture,2>& captures,
            const cxc::gpu_compile::NativeProgramSourceBridge& bridge,
            const native::NativeProgramCandidateMachineGate& gate,
            const cxc::gpu_compile::NativeProgramCallerAbiSeal& seal,
            const std::array<NativeProgramGroupedPending,2>& pending,
            std::size_t findings,unsigned edition) {
        using namespace lowir;using namespace cxc::gpu_compile;
        NativeProgramGroupedFinalInput out;
        const auto fail=[&](const char* why){out.error_=why;return out;};
        auto& v=out.value_;
        if(edition!=23||!gate.observed())return fail("grouped-final-profile");
        if(findings!=NativeProgramGroupedOwnership::pending_rows||
           !pending[0].matches(p,captures[0],0)||!pending[1].matches(p,captures[1],1))
            return fail("grouped-final-source-pending");
        if(const char* error=native_program_source_bridge_preopt(p,bridge,seal))return fail(error);
        if(captures[0].definitions!=3||captures[1].definitions!=2||
           captures[0].source.empty()||captures[1].source.empty()||
           captures[0].source==captures[1].source)return fail("grouped-final-source-coverage");
        unsigned n=0;
        for(unsigned unit=0;unit<captures.size();++unit) {
            const auto& cap=captures[unit];v.sources_[unit]=cap.source;
            for(unsigned i=0;i<cap.definitions;++i) {
                const auto& def=cap.functions[i];const auto id=def.symbol;
                if(!native_program_bound_definition(p,def))return fail("grouped-final-definition");
                const auto r=gate.role(p,seal,id);
                const auto expected=unit==0?NativeProgramEntryRole::provider:
                    i==0?NativeProgramEntryRole::caller:NativeProgramEntryRole::tag;
                if(r!=expected||
                   (unit&&id!=(i?bridge.tag:bridge.caller))||
                   (!unit&&id!=bridge.providers[i]))
                    return fail("grouped-final-role");
                const auto& sym=p.symbols[id];
                const auto name=sym.metadata.object?sym.metadata.object:sym.name;
                const auto signature=p.functions[def.function].signature;
                if(signature>=p.signatures.size()||!name||name>=p.names.size()||
                   !p.spelling(name)[0])return fail("grouped-final-definition-identity");
                const auto role=!unit?GroupedExpectedRole::provider:
                    !i?GroupedExpectedRole::caller:GroupedExpectedRole::tag;
                v.definitions_[n++]={id,signature,unit,role,UINT32_MAX,UINT32_MAX,p.spelling(name)};
            }
        }
        for(unsigned i=0;i<seal.sites.size();++i) {
            const auto& s=seal.sites[i];
            v.edges_[i]={bridge.caller,s.callee,s.signature,s.call,s.slot,s.provider};
        }
        for(unsigned i=0;i<bridge.owners.size();++i) {
            const auto& r=bridge.owners[i];v.owners_[i]={r.ordinal,r.slot,r.provider};
        }
        for(unsigned i=0;i<bridge.reads.size();++i) {
            const auto& r=bridge.reads[i];
            v.reads_[i]={r.caller,r.callee,r.boolean_getter,r.destination,
                r.field.instruction,r.field.offset,r.field.width,r.guard_bit};
        }
        v.edition_=edition;v.caller_=bridge.caller;v.layout_=bridge.layout;
        out.program_=&p;out.seal_=&seal;out.error_=nullptr;return out;
    }
};
inline NativeProgramGroupedOwnership NativeProgramGroupedOwnership::seal(
        const NativeProgramGroupedFinalInput& input,const lowir::Program& p,
        const native::object::ObjectFile& object,const native::ObjectStats& stats,
        const cxc::gpu_compile::NativeProgramPhysicalAbiObservation& physical,
        const NativeProgramPhysicalScopeIdentity& origin,const std::vector<uint8_t>& retained) {
    using namespace cxc::gpu_compile;
    NativeProgramGroupedOwnership out;
    const auto fail=[&](const char* why){out.error_=why;return out;};
    if(!input.observed()||input.program_!=&p||input.seal_!=&stats.program_caller_abi||
       !stats.strict_machine)return fail("grouped-final-live-input");
    const auto& selected=stats.selected_caller_abi;
    if(!selected.observed()||selected.caller!=input.value_.caller_||
       selected.calls!=8||selected.provider_calls!=4||selected.tag_calls!=4||
       selected.register_arguments!=12||selected.stack_bytes)
        return fail("grouped-final-selected");
    if(!origin.matches(p,object,retained)||
       !physical.observed()||!physical.control.observed()||
       !physical.provider_machine.observed()||!physical.layout_elf.observed()||
       !physical.entry_abi.observed()||!physical.target_abi.observed()||
       !physical.layout_elf.exact_image_retained||physical.layout_elf.image_reused||
       retained.size()!=physical.layout_elf.elf_bytes)return fail("grouped-final-physical-retained");
    const auto& target=physical.target_abi;const auto& entry=physical.entry_abi;
    const auto& layout=physical.layout_elf;
    if(target.caller!=input.value_.caller_||target.definitions!=5||target.calls!=8||
       target.parameters!=7||target.returns!=9||target.register_arguments!=12||
       target.aligned_calls!=target.calls||target.preserved_frames!=5||target.echoes!=3||
       target.symbol_identities!=5||target.decoded_identities!=5||
       entry.definitions!=target.definitions||entry.parameters!=target.parameters||
       entry.returns!=target.returns||entry.direct_calls!=target.calls||
       entry.placed_decoded!=target.definitions||entry.hidden_result_echo_observed!=3||
       entry.hidden_result_echo_unproved||physical.provider_machine.functions!=3||
       physical.provider_machine.echoes!=3||physical.control.hypotheses!=1024||
       physical.owners!=4||physical.reads!=6||physical.calls!=8||
       physical.register_arguments!=12||physical.stack_arguments||
       layout.decoded_functions!=target.definitions||layout.placed_items!=6||
       layout.decoded_items!=layout.placed_items||layout.placed_bytes!=layout.decoded_bytes||
       layout.placed_alignment!=layout.decoded_alignment||!layout.placed_bytes||
       !layout.placed_alignment||layout.roundtrips!=1||
       layout.placed_object_symbol==UINT32_MAX||layout.decoded_object_symbol==UINT32_MAX)
        return fail("grouped-final-physical-coverage");
    if(stats.retained_machine_ranges.size()!=5||!stats.pruned_machine_symbols.empty()||
       stats.expected_provider_abi_entries!=3||stats.abi_functions!=target.definitions||
       stats.abi_calls!=target.calls||stats.abi_parameter_checks!=target.parameters+target.register_arguments||
       stats.abi_return_checks!=target.returns+target.definitions+target.calls||
       stats.abi_register_arguments!=stats.abi_parameter_checks||
       stats.abi_stack_arguments||stats.abi_stack_argument_bytes||
       physical.generic_functions!=target.definitions||!physical.generic_instructions||
       !physical.generic_bytes||!stats.select.mir_instructions)
        return fail("grouped-final-generic-machine-coverage");
    out=input.value_;uint64_t machine_bytes=0;
    for(auto& def:out.definitions_) {
        const NativeProgramEntryAbiRow* observed=nullptr;
        for(const auto& r:entry.rows)if(r.symbol==def.symbol) {
            if(observed)return fail("grouped-final-entry-duplicate");observed=&r;
        }
        const native::MachineFunctionRange* range=nullptr;
        for(const auto& r:stats.retained_machine_ranges)if(r.lowir_symbol==def.symbol) {
            if(range)return fail("grouped-final-range-duplicate");range=&r;
        }
        const auto role=def.role==GroupedExpectedRole::provider?NativeProgramEntryRole::provider:
            def.role==GroupedExpectedRole::caller?NativeProgramEntryRole::caller:NativeProgramEntryRole::tag;
        if(!observed||!observed->observed()||!range||!range->size||
           observed->role!=role||observed->placed_symbol!=range->object_symbol||
           observed->decoded_symbol==UINT32_MAX||observed->section!=range->section||
           observed->offset!=range->offset||observed->size!=range->size||
           observed->signature!=def.signature)return fail("grouped-final-entry-identity");
        unsigned decoded=0;
        for(const auto& r:layout.decoded_rows)if(r.symbol==def.symbol&&r.placed==range->object_symbol&&
           r.decoded==observed->decoded_symbol)++decoded;
        if(decoded!=1||range->size>UINT64_MAX-machine_bytes)return fail("grouped-final-decoded-identity");
        machine_bytes+=range->size;def.placed=range->object_symbol;def.decoded=observed->decoded_symbol;
    }
    if(machine_bytes!=physical.generic_bytes)return fail("grouped-final-range-coverage");
    for(const auto& edge:out.edges_) {
        unsigned matches=0;
        for(const auto& row:target.rows)if(row.call==edge.call) {
            if(row.callee!=edge.callee||row.signature!=edge.signature||row.slot!=edge.slot||
               row.provider!=edge.provider||!row.stack_aligned||row.stack_bytes)
                return fail("grouped-final-call-identity");
            ++matches;
        }
        if(matches!=1)return fail("grouped-final-call-coverage");
    }
    out.bytes_=retained.size();out.layout_placed_=layout.placed_object_symbol;
    out.layout_decoded_=layout.decoded_object_symbol;out.layout_items_=layout.placed_items;
    out.layout_bytes_=layout.placed_bytes;out.layout_alignment_=layout.placed_alignment;
    out.generic_instructions_=physical.generic_instructions;out.generic_bytes_=physical.generic_bytes;
    out.mir_instructions_=stats.select.mir_instructions;
    out.abi_functions_=stats.abi_functions;out.abi_calls_=stats.abi_calls;
    out.abi_parameters_=stats.abi_parameter_checks;out.abi_returns_=stats.abi_return_checks;
    out.abi_register_arguments_=stats.abi_register_arguments;
    out.control_hypotheses_=physical.control.hypotheses;out.provider_echoes_=physical.provider_machine.echoes;
    out.error_=nullptr;return out;
}
} // namespace driver

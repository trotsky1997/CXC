// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "gpu_compile/native_program_caller_abi_facts.hpp"
#include "formal/native_rule_registry.hpp"
#include <array>
namespace cxc { namespace gpu_compile {
// Stable typed view over actual existing in-memory CXC predicates. It is
// deliberately not a new checker, theorem prover, or generic admission.
inline constexpr std::string_view native_formal_scope=formal::native_expected_scope;
inline constexpr std::string_view native_formal_schema="cxc.native-formal-observation.v1";
struct NativeFormalProofObservation {
    formal::Status status=formal::Status::not_applicable;
    // Ordinary observation never admits Native Strict or final proof.
    static constexpr bool final_admission=false;
    std::array<formal::Obligation,10> obligations{{
        {formal::rule_id(formal::RuleId::source_normal_handoff_effects),formal::State::not_run,"scope-not-selected"},
        {formal::rule_id(formal::RuleId::preopt_caller_abi),formal::State::not_run,"prior-obligation"},
        {formal::rule_id(formal::RuleId::selected_caller_abi),formal::State::not_run,"prior-obligation"},
        {formal::rule_id(formal::RuleId::physical_caller_footprint),formal::State::not_run,"prior-obligation"},
        {formal::rule_id(formal::RuleId::normal_scalar_control),formal::State::not_run,"prior-obligation"},
        {formal::rule_id(formal::RuleId::same_program_provider_machine),formal::State::not_run,"prior-obligation"},
        {formal::rule_id(formal::RuleId::same_program_layout_elf),formal::State::not_run,"prior-obligation"},
        {formal::rule_id(formal::RuleId::exceptional_control_lifetime),formal::State::not_run,"prior-obligation"},
        {formal::rule_id(formal::RuleId::general_abi),formal::State::not_run,"prior-obligation"},
        {formal::rule_id(formal::RuleId::final_strict_admission),formal::State::pending,"ordinary-observation-only"}
    }};
};
// Result statuses depend on actual predicate outcomes, not report JSON or
// expected counter values. Downstream obligations are not inferred.
inline NativeFormalProofObservation observe_native_formal_proof(
        const NativeProgramCallerAbiSeal& seal,
        const NativeProgramSelectedAbiObservation& selected,
        const NativeProgramPhysicalAbiObservation& physical) {
    NativeFormalProofObservation out;
    const auto pass=[&](unsigned i){
        out.obligations[i].state=formal::State::observed;out.obligations[i].reason.clear();
    };
    const auto refuse=[&](unsigned i,std::string_view reason){
        out.status=formal::Status::refused;out.obligations[i].state=formal::State::refused;
        out.obligations[i].reason=reason.empty()?"missing-actual-predicate":std::string(reason);
    };
    if(!seal.formal_attempted) {
        if(seal.observed()||selected.observed()||physical.observed()||
           seal.control.observed()||physical.control.observed()||
           seal.provider_machine.observed()||physical.provider_machine.observed()||
           seal.layout.observed()||physical.layout_elf.observed()||seal.scoped_lifetime.observed()||physical.target_abi.observed())
            refuse(0,"inconsistent-unselected-predicate");
        return out;
    }
    pass(0); // actual handoff/effect predicate selected the scope
    if(!seal.observed()){refuse(1,seal.error);return out;}
    if(seal.caller==lowir::kNoId){refuse(1,"invalid-caller-identity");return out;}
    pass(1);
    if(!selected.observed()){refuse(2,selected.error);return out;}
    if(selected.caller!=seal.caller){refuse(2,"selected-caller-identity");return out;}
    pass(2);
    if(!physical.observed()){refuse(3,physical.error);return out;}
    pass(3);
    if(!seal.control.observed()){refuse(4,seal.control.error);return out;}
    if(!physical.control.observed()){refuse(4,physical.control.error);return out;}
    pass(4);
    if(!seal.provider_machine.observed()){refuse(5,seal.provider_machine.error);return out;}
    if(!physical.provider_machine.observed()){refuse(5,physical.provider_machine.error);return out;}
    pass(5);
    if(!seal.layout.observed()){refuse(6,seal.layout.error);return out;}
    if(!physical.layout_elf.observed()){refuse(6,physical.layout_elf.error);return out;}
    if(!physical.layout_elf.image_reused){refuse(6,"missing-actual-ordinary-elf-image");return out;}
    pass(6);
    if(seal.scoped_lifetime.error){refuse(7,seal.scoped_lifetime.error);return out;}
    if(seal.scoped_lifetime.caller!=seal.caller){refuse(7,"scoped-lifetime-caller-identity");return out;}
    if(!seal.scoped_lifetime.observed()){refuse(7,"missing-scoped-lifetime-predicate");return out;}
    pass(7);
    if(physical.target_abi.error){refuse(8,physical.target_abi.error);return out;}
    if(physical.target_abi.caller!=seal.caller){refuse(8,"target-abi-caller-identity");return out;}
    if(!physical.target_abi.observed()){refuse(8,"missing-target-abi-predicate");return out;}
    pass(8);out.status=formal::Status::observed;return out;
}
} }

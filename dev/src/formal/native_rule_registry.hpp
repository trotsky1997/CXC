// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "formal/proof_status.hpp"
#include <array>
#include <cstdint>
namespace cxc::formal {
// Versioned actual producer catalog. This is dependency/diagnostic metadata,
// not a solver, proof result, or permission to consume a historical report.
inline constexpr std::string_view native_rule_graph_schema="cxc.native-formal-rule-graph.v2";
inline constexpr std::string_view native_expected_scope="native.expected.normal-caller.v1";
inline constexpr unsigned native_rule_registry_revision=1;
enum class RuleId : uint8_t {
    source_normal_handoff_effects,preopt_caller_abi,selected_caller_abi,
    physical_caller_footprint,normal_scalar_control,same_program_provider_machine,
    same_program_layout_elf,exceptional_control_lifetime,general_abi,
    final_strict_admission,count
};
enum class RuleImplementation : uint8_t { active,pending };
enum class Evidence : uint8_t {
    ordered_unit_provenance,source_semantic_identity,normal_handoff,projected_call_effects,
    program_symbol_signature,preopt_use_def,caller_region_identity,direct_call_constants,
    selected_mir_call_identity,target_register_stack_plan,placed_machine_range,
    physical_relocation_identity,independent_machine_decoder,preopt_scalar_control_cfg,
    placed_scalar_control,exhaustive_normal_path_traces,provider_store_return_identity,
    provider_destructor_closure,source_layout_query_identity,typed_readonly_data_identity,
    actual_elf_roundtrip,exception_cfg_cleanup,initialization_ownership_lifetime,
    target_abi_return_call_boundary,actual_strict_gate,count
};
enum class Revision : uint8_t {
    ordered_source_closure,compiler_sdk_options_target,semantic_graph,program_lowir,
    cfg_ssa_region,mir_selection,placed_object,elf_serialization,exception_lifetime,
    strict_policy,count
};
enum class Diagnostic : uint8_t { unsupported,possibly_uninitialized_read,count };
using Mask=uint32_t;
template<class E>constexpr Mask bit(E e){return Mask(1)<<unsigned(e);}
template<class E,class... Rest>constexpr Mask mask(E e,Rest... r){return (bit(e)|...|bit(r));}
inline constexpr std::array<std::string_view,unsigned(RuleId::count)> rule_ids{{
    "source-normal-handoff-effects","preopt-caller-abi","selected-caller-abi",
    "physical-caller-footprint","normal-scalar-control","same-program-provider-machine",
    "same-program-layout-elf","exceptional-control-lifetime","general-abi",
    "final-strict-admission"
}};
inline constexpr std::array<std::string_view,unsigned(Evidence::count)> evidence_ids{{
    "ordered-unit-provenance","source-semantic-identity","normal-handoff","projected-call-effects",
    "program-symbol-signature","preopt-use-def","caller-region-identity","direct-call-constants",
    "selected-mir-call-identity","target-register-stack-plan","placed-machine-range",
    "physical-relocation-identity","independent-machine-decoder","preopt-scalar-control-cfg",
    "placed-scalar-control","exhaustive-normal-path-traces","provider-store-return-identity",
    "provider-destructor-closure","source-layout-query-identity","typed-readonly-data-identity",
    "actual-elf-roundtrip","exception-cfg-cleanup","initialization-ownership-lifetime",
    "target-abi-return-call-boundary","actual-strict-gate"
}};
inline constexpr std::array<std::string_view,unsigned(Revision::count)> revision_ids{{
    "ordered-source-closure","compiler-sdk-options-target","semantic-graph","program-lowir",
    "cfg-ssa-region","mir-selection","placed-object","elf-serialization","exception-lifetime",
    "strict-policy"
}};
// Existing actual Strict diagnostic category definitions, not emitted
// findings. CXN0001 marks unsupported; CXN1003 is a possibly uninitialized
// scalar read and is a substantive existing rejection, not unsupported.
struct DiagnosticCategory {std::string_view code,category,meaning;};
inline constexpr std::array<DiagnosticCategory,unsigned(Diagnostic::count)> diagnostic_categories{{
    {"CXN0001","unsupported","required proof unavailable or outside checked scope"},
    {"CXN1003","possibly-uninitialized-read","possibly uninitialized scalar read"}
}};
struct RuleDescriptor {
    RuleId id;
    RuleImplementation implementation;
    Mask prerequisites,requirements,invalidated_by,diagnostics;
};
using NativeRuleRegistry=std::array<RuleDescriptor,unsigned(RuleId::count)>;
inline constexpr NativeRuleRegistry native_expected_rule_registry=[] {
    using R=RuleId;using E=Evidence;using V=Revision;using D=Diagnostic;using I=RuleImplementation;
    return NativeRuleRegistry{{
        {R::source_normal_handoff_effects,I::active,0,
         mask(E::ordered_unit_provenance,E::source_semantic_identity,E::normal_handoff,E::projected_call_effects),
         mask(V::ordered_source_closure,V::compiler_sdk_options_target,V::semantic_graph,V::program_lowir,V::cfg_ssa_region),bit(D::unsupported)},
        {R::preopt_caller_abi,I::active,bit(R::source_normal_handoff_effects),
         mask(E::program_symbol_signature,E::preopt_use_def,E::caller_region_identity,E::direct_call_constants),
         mask(V::compiler_sdk_options_target,V::program_lowir,V::cfg_ssa_region),bit(D::unsupported)},
        {R::selected_caller_abi,I::active,bit(R::preopt_caller_abi),
         mask(E::selected_mir_call_identity,E::target_register_stack_plan),
         mask(V::compiler_sdk_options_target,V::program_lowir,V::mir_selection),bit(D::unsupported)},
        {R::physical_caller_footprint,I::active,bit(R::selected_caller_abi),
         mask(E::placed_machine_range,E::physical_relocation_identity,E::independent_machine_decoder),
         mask(V::compiler_sdk_options_target,V::mir_selection,V::placed_object),bit(D::unsupported)},
        {R::normal_scalar_control,I::active,mask(R::preopt_caller_abi,R::physical_caller_footprint),
         mask(E::preopt_scalar_control_cfg,E::placed_scalar_control,E::exhaustive_normal_path_traces),
         mask(V::program_lowir,V::cfg_ssa_region,V::mir_selection,V::placed_object),bit(D::unsupported)},
        {R::same_program_provider_machine,I::pending,mask(R::source_normal_handoff_effects,R::selected_caller_abi,R::physical_caller_footprint,R::normal_scalar_control),
         mask(E::provider_store_return_identity,E::provider_destructor_closure,E::placed_machine_range,E::physical_relocation_identity,E::independent_machine_decoder),
         mask(V::semantic_graph,V::program_lowir,V::mir_selection,V::placed_object),bit(D::unsupported)},
        {R::same_program_layout_elf,I::pending,bit(R::same_program_provider_machine),
         mask(E::source_layout_query_identity,E::typed_readonly_data_identity,E::actual_elf_roundtrip),
         mask(V::ordered_source_closure,V::semantic_graph,V::program_lowir,V::placed_object,V::elf_serialization),bit(D::unsupported)},
        {R::exceptional_control_lifetime,I::pending,mask(R::source_normal_handoff_effects,R::normal_scalar_control),
         mask(E::exception_cfg_cleanup,E::initialization_ownership_lifetime),
         mask(V::semantic_graph,V::program_lowir,V::cfg_ssa_region,V::exception_lifetime,V::strict_policy),mask(D::unsupported,D::possibly_uninitialized_read)},
        {R::general_abi,I::pending,mask(R::selected_caller_abi,R::physical_caller_footprint,R::same_program_provider_machine,R::same_program_layout_elf),
         mask(E::target_abi_return_call_boundary,E::target_register_stack_plan,E::actual_elf_roundtrip),
         mask(V::compiler_sdk_options_target,V::mir_selection,V::placed_object,V::elf_serialization),bit(D::unsupported)},
        {R::final_strict_admission,I::pending,mask(R::normal_scalar_control,R::same_program_provider_machine,R::same_program_layout_elf,R::exceptional_control_lifetime,R::general_abi),
         bit(E::actual_strict_gate),mask(V::compiler_sdk_options_target,V::strict_policy),mask(D::unsupported,D::possibly_uninitialized_read)}
    }};
}();
inline constexpr std::string_view rule_id(RuleId id) {
    return unsigned(id)<rule_ids.size()?rule_ids[unsigned(id)]:std::string_view{};
}
inline constexpr std::string_view name(RuleImplementation i) {
    switch(i){case RuleImplementation::active:return "active";case RuleImplementation::pending:return "pending";}
    return "pending";
}
// Validate bounded catalog identity, direct topological dependency
// references and bit vocabulary. Pending edges are planned requirements,
// not asserted proof. No inference from the catalog itself is allowed.
inline constexpr bool valid_native_rule_registry(const NativeRuleRegistry& registry) {
    constexpr auto evidence_mask=(Mask(1)<<unsigned(Evidence::count))-1;
    constexpr auto revision_mask=(Mask(1)<<unsigned(Revision::count))-1;
    constexpr auto diagnostic_mask=(Mask(1)<<unsigned(Diagnostic::count))-1;
    for(unsigned i=0;i<registry.size();++i) {
        const auto& r=registry[i];
        if(unsigned(r.id)!=i||rule_id(r.id).empty()||
           r.implementation!=(i<5?RuleImplementation::active:RuleImplementation::pending)||
           (r.prerequisites&~((Mask(1)<<i)-1))||bool(r.prerequisites)!=bool(i)||
           !r.requirements||(r.requirements&~evidence_mask)||!r.invalidated_by||(r.invalidated_by&~revision_mask)||
           !r.diagnostics||(r.diagnostics&~diagnostic_mask))return false;
        for(unsigned j=0;j<i;++j)if((r.prerequisites&(Mask(1)<<j))&&
            r.implementation==RuleImplementation::active&&registry[j].implementation!=RuleImplementation::active)return false;
    }
    return true;
}
static_assert(valid_native_rule_registry(native_expected_rule_registry));
} // namespace cxc::formal

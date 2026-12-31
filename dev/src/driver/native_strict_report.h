// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "driver/native_strict_parser_ledger.h"
#include "driver/native_strict_byte_ledger.h"
#include "driver/native_output_transaction.h"
#include "driver/native_grouped_expected_ownership.hpp"
#include "support/json_string.h"
#include "gpu_compile/native_strict_allocation_lifetime.hpp"
#include "native/object/native_runtime_obligation_record.h"
#include "sema/native_strict_allocation_source.h"
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace driver {
struct NativeStrictDiagnostic {
    std::string code, message, file;
    uint64_t line = 0, column = 0;
    bool unsupported = false;
};

struct NativeStrictReport {
    bool provisional_runtime=false;
    cxc::gpu_compile::NativeAllocationLifetimeIdentity provisional_allocation;
    cxc::gpu_compile::NativeAllocationLifetimeLowir provisional_lowir;
    native::NativeRuntimeAllocationRecord provisional_record;
    uint32_t provisional_function_index=UINT32_MAX;
    uint64_t provisional_extent=0;
    std::size_t provisional_role_declarations=0;
    bool provisional_machine=false;
    std::size_t functions = 0;
    unsigned cxx_edition = 0;
    std::size_t edition_feature_checks = 0;
    std::size_t loop_proof_checks = 0, control_transfer_checks = 0;
    std::size_t object_layout_checks=0, object_lifetime_checks=0, member_access_checks=0, object_call_checks=0;
    std::size_t mixed_union_pattern_checks=0,mixed_union_concrete_checks=0,mixed_union_lifetime_checks=0,mixed_union_reads=0;
    std::size_t mixed_union_value_lifetimes=0,mixed_union_error_lifetimes=0;
    std::size_t mixed_union_value_regions=0,mixed_union_error_enum_regions=0,mixed_union_error_u64_regions=0,mixed_union_nested_projections=0;
    std::size_t wide_record_layout_checks=0,wide_record_lifetime_checks=0,wide_record_enum_fields=0,wide_record_u64_fields=0,wide_record_reads=0,wide_record_writes=0,wide_record_enum_regions=0,wide_record_u64_regions=0;
    std::size_t empty_storage_lifetimes=0,empty_storage_slots=0,empty_storage_clears=0;
    std::size_t object_memory_regions=0, object_field_reads=0, object_field_writes=0;
    std::size_t union_layout_checks=0,union_lifetime_checks=0,union_read_checks=0,union_write_checks=0,union_merge_checks=0,union_physical_regions=0;
    std::size_t byte_read_checks=0,byte_write_checks=0,byte_physical_regions=0;
    std::size_t wide_comparisons=0,wide_subtractions=0,wide_lowir_comparisons=0,wide_lowir_subtractions=0;
    std::size_t wide_narrowings=0,wide_lowir_narrowings=0,wide_narrow_guard_edges=0;
    std::size_t wide_additions=0,wide_lowir_additions=0,wide_addition_guard_edges=0;
    std::size_t selector_edges=0,selector_calls=0,selector_expressions=0,selector_initializers=0;
    std::size_t selector_functions=0,selector_not_lowered=0;
    std::size_t inert_record_declaration_checks=0,inert_record_field_checks=0,inert_record_bytes=0,inert_record_demand_checks=0;
    std::size_t inert_record_embedded_fields=0,inert_record_embedded_bytes=0;
    std::size_t numeric_trait_classes=0,numeric_trait_values=0,numeric_trait_functions=0;
    std::size_t type_only_template_checks=0,type_only_template_alias_checks=0,type_only_template_partial_checks=0,type_only_template_demand_checks=0;
    std::size_t type_only_selector_empty_primary_checks=0;
    std::size_t same_type_primary_checks=0,same_type_partial_checks=0,same_type_concrete_checks=0,same_type_value_checks=0;
    std::size_t cv_composition_pattern_checks=0,cv_composition_forward_checks=0,cv_composition_concrete_checks=0,cv_composition_result_checks=0;
    std::size_t unary_type_primary_checks=0,unary_type_partial_checks=0,unary_type_concrete_checks=0,unary_type_value_checks=0;
    std::size_t unary_const_checks=0,unary_lvalue_checks=0,unary_rvalue_checks=0;
    std::size_t unary_pointer_checks=0;
    std::size_t pointer_delegate_pattern_checks=0,pointer_delegate_concrete_checks=0,pointer_delegate_cv_checks=0,pointer_delegate_impl_checks=0,pointer_delegate_value_checks=0;
    std::size_t remove_pointer_pattern_checks=0,remove_pointer_forward_checks=0,remove_pointer_concrete_checks=0,remove_pointer_cv_checks=0,remove_pointer_predicate_checks=0,remove_pointer_impl_checks=0,remove_pointer_selector_checks=0,remove_pointer_result_checks=0;
    std::size_t trivial_copy_pattern_checks=0,trivial_copy_concrete_checks=0,trivial_copy_fold_checks=0,trivial_copy_value_checks=0;
    std::size_t trivial_copy_forward_pattern_checks=0,trivial_copy_forward_value_checks=0,trivial_copy_forward_fold_checks=0,trivial_copy_forward_member_checks=0;
    std::size_t expected_alternative_pattern_checks=0,expected_alternative_concrete_checks=0,expected_alternative_assert_checks=0,expected_alternative_value_checks=0;
    std::size_t expected_alternative_assert_demands=0,expected_alternative_value_demands=0;
    std::size_t expected_alternative_assert_consumed=0,expected_alternative_value_consumed=0;
    std::size_t expected_primary_constraint_observations=0,expected_primary_constraint_value_sites=0,expected_primary_constraint_error_sites=0;
    std::size_t expected_primary_constraint_complete_suffixes=0,expected_primary_constraint_new_demands=0,expected_primary_constraint_new_selected=0,expected_primary_constraint_new_other=0;
    std::size_t expected_primary_constraint_prior_demands=0,expected_primary_constraint_prior_storage_reads=0,expected_primary_constraint_final_demands=0,expected_primary_constraint_final_storage_reads=0;
    std::size_t expected_primary_constraint_value_new_selected=0,expected_primary_constraint_error_new_selected=0;
    std::size_t expected_primary_constraint_value_final_demands=0,expected_primary_constraint_error_final_demands=0;
    std::size_t expected_primary_constraint_linked_unexpected_prior=0,expected_primary_constraint_linked_unexpected_error=0;
    std::size_t expected_primary_constraint_consumed=0,expected_primary_constraint_remaining=0;
    std::size_t expected_primary_constraint_value_consumed=0,expected_primary_constraint_error_consumed=0;
    std::size_t expected_return_source_rows=0,expected_return_source_enrollments=0,expected_return_source_errors=0,expected_return_source_values=0;
    std::size_t expected_caller_source_rows=0,expected_caller_source_enrollments=0,expected_caller_source_reads=0,expected_source_pending=0;
    std::size_t expected_provider_unexpected_primaries=0,expected_provider_unexpected_guides=0,expected_provider_unexpected_selections=0;
    std::size_t expected_provider_primary_declarations=0,expected_provider_primary_constraints=0;
    std::size_t expected_provider_void_forward_observed=0,expected_provider_void_forward_declarations=0;
    std::size_t expected_provider_declaration_aliases=0,expected_provider_alias_prototypes=0;
    std::size_t expected_provider_identity_assertions=0;
    std::size_t expected_provider_layout_objects=0,expected_provider_layout_queries=0;
    std::size_t expected_provider_source_functions=0,expected_provider_source_returns=0,expected_provider_source_errors=0,expected_provider_source_values=0;
    // Diagnostic-only backend outcome, not a validated physical proof.
    std::size_t expected_provider_selection_sealed=0,expected_provider_selection_structural=0,
        expected_provider_selection_attempts=0,expected_provider_selection_completed=0,
        expected_provider_selection_refused=0,expected_provider_selection_mir_instructions=0,
        expected_provider_selection_retained=0,expected_provider_selection_pruned=0,
        expected_provider_selection_own_abi_entries=0;
    // Diagnostic machine observations only; final machine/object flags stay false.
    std::size_t expected_provider_generic_machine_functions=0,expected_provider_generic_machine_instructions=0,
        expected_provider_generic_machine_bytes=0,expected_provider_generic_machine_branches=0,
        expected_provider_generic_machine_relocations=0,expected_provider_generic_machine_sections=0,
        expected_provider_generic_machine_symbols=0;
    std::size_t expected_provider_exact_machine_functions=0,expected_provider_exact_machine_instructions=0,
        expected_provider_exact_machine_bytes=0,expected_provider_exact_machine_stores=0,
        expected_provider_exact_machine_returns=0;
    // In-memory placed and decoded layout observations only.
    std::size_t expected_provider_placed_layout_objects=0,expected_provider_placed_layout_items=0,
        expected_provider_placed_layout_bytes=0,expected_provider_placed_layout_alignment=0;
    std::size_t expected_provider_decoded_layout_objects=0,expected_provider_decoded_layout_items=0,
        expected_provider_decoded_layout_bytes=0,expected_provider_decoded_layout_alignment=0;
    std::size_t expected_provider_diagnostic_elf_roundtrips=0,expected_provider_diagnostic_elf_bytes=0;
    // Diagnostic provider-local normal full-expression/cleanup observation.
    std::size_t expected_provider_lifetime_closures=0,expected_provider_lifetime_destructors=0,
        expected_provider_lifetime_returns=0,expected_provider_lifetime_regions=0,
        expected_provider_lifetime_materialized=0,expected_provider_lifetime_cleanup_entries=0;
    bool expected_provider_preopt_pending=false;
    std::size_t expected_provider_preopt_functions=0,expected_provider_preopt_data_objects=0,
        expected_provider_preopt_data_items=0,expected_provider_preopt_data_bytes=0,expected_provider_preopt_data_alignment=0;
    std::size_t expected_provider_preopt_return_functions=0,expected_provider_preopt_return_regions=0,
        expected_provider_preopt_return_instructions=0,expected_provider_preopt_return_uses=0,
        expected_provider_preopt_return_cfg_blocks=0,expected_provider_preopt_return_errors=0,expected_provider_preopt_return_values=0;
    std::size_t unexpected_constraint_observations=0,unexpected_constraint_complete_suffixes=0,unexpected_constraint_new_demands=0,unexpected_constraint_new_selected=0,unexpected_constraint_new_other=0;
    std::size_t unexpected_constraint_prior_demands=0,unexpected_constraint_prior_storage_reads=0,unexpected_constraint_final_demands=0,unexpected_constraint_final_storage_reads=0;
    std::size_t unexpected_constraint_consumed=0,unexpected_constraint_remaining=0;
    std::size_t unexpected_source_layouts=0,unexpected_source_constructors=0,unexpected_source_getters=0,unexpected_source_initialized=0;
    std::size_t unexpected_source_guides=0,unexpected_source_destinations=0,unexpected_source_reads=0,unexpected_source_enrollments=0;
    std::size_t unexpected_source_guide_declarations=0,unexpected_source_guide_selections=0,unexpected_source_demands=0;
    std::size_t unexpected_source_rule_primaries=0,unexpected_source_rule_guides=0,unexpected_source_rule_aliases=0,unexpected_source_rule_owners=0,unexpected_source_rule_reads=0;
    bool unexpected_lowir_pending=false;
    std::size_t unexpected_lowir_plans=0,unexpected_lowir_regions=0,unexpected_lowir_loads=0,unexpected_lowir_stores=0;
    std::size_t unexpected_lowir_getter_reads=0,unexpected_lowir_compares=0;
    // Internal exact emitted symbol and bit contract from the verified
    // same-unit source/LowIR witness. No semantic pointer survives here.
    uint32_t unexpected_machine_symbol=UINT32_MAX;
    uint64_t unexpected_machine_initial[2]={},unexpected_machine_compare[2]={};
    uint32_t unexpected_machine_returns[3]={};
    bool unexpected_machine_verified=false;
    std::size_t unexpected_machine_functions=0,unexpected_machine_regions=0,unexpected_machine_loads=0,
        unexpected_machine_stores=0,unexpected_machine_compares=0,unexpected_machine_branches=0,
        unexpected_machine_returns_checked=0,unexpected_machine_bytes=0,unexpected_machine_instructions=0;
    std::size_t reference_or_pattern_checks=0,reference_or_concrete_checks=0,reference_or_operand_checks=0,reference_or_value_checks=0;
    std::size_t type_only_forward_alias_checks=0;
    std::size_t type_only_void_pack_alias_checks=0;
    std::size_t inert_value_primary_checks=0,inert_value_alias_template_checks=0,inert_boolean_value_alias_checks=0,inert_value_demand_checks=0;
    // Separate report-only source declaration identity evidence. Never
    // contributes to runtime enum/record admission or accepted().
    std::size_t grouped_expected_provider_declaration_witnesses=0,grouped_expected_caller_declaration_witnesses=0,
        grouped_expected_enum_declarations=0,grouped_expected_enum_enumerators=0,
        grouped_expected_record_declarations=0,grouped_expected_record_fields=0,grouped_expected_record_bytes=0,
        grouped_independent_record_declarations=0,grouped_independent_record_fields=0,grouped_independent_record_bytes=0,
        grouped_inert_template_declarations=0,grouped_inert_alias_declarations=0;
    std::size_t grouped_expected_provider_storage_declarations=0,grouped_expected_provider_storage_members=0,grouped_expected_provider_unexpected_primaries=0,
        grouped_expected_provider_unexpected_guides=0,grouped_expected_provider_unexpected_selections=0,grouped_expected_provider_primary_declarations=0,
        grouped_expected_provider_primary_constraints=0,grouped_expected_provider_void_forward_observed=0,grouped_expected_provider_void_forward_declarations=0,
        grouped_expected_provider_declaration_aliases=0,grouped_expected_provider_alias_prototypes=0,grouped_expected_provider_identity_assertions=0,
        grouped_expected_provider_layout_objects=0,grouped_expected_provider_layout_queries=0;
    std::string grouped_expected_provider_source_status="not-applicable",grouped_expected_provider_source_failure="no-provider-source-role";
    bool grouped_expected_provider_source_demand_observed=false;
    std::size_t grouped_expected_provider_source_pending_rows=0,grouped_expected_diagnostic_collection_lowered_units=0;
    bool grouped_expected_diagnostic_collection_provider_pending=false,
        grouped_expected_diagnostic_collection_caller_attempted=false,
        grouped_expected_diagnostic_collection_caller_source_checked=false;
    std::size_t grouped_expected_provider_source_definitions=0,grouped_expected_provider_source_roles=0,grouped_expected_provider_source_external_providers=0,
        grouped_expected_provider_source_root_demands=0,grouped_expected_provider_source_member_demands=0,grouped_expected_provider_source_distinct_demands=0,
        grouped_expected_provider_source_lists=0,grouped_expected_provider_source_guard_trap_edges=0,grouped_expected_provider_source_functions=0,grouped_expected_provider_source_returns=0,
        grouped_expected_provider_source_errors=0,grouped_expected_provider_source_values=0;
    std::size_t grouped_expected_caller_storage_declarations=0,grouped_expected_caller_storage_members=0,grouped_expected_caller_unexpected_primaries=0,
        grouped_expected_caller_unexpected_guides=0,grouped_expected_caller_unexpected_selections=0,grouped_expected_caller_primary_declarations=0,
        grouped_expected_caller_primary_constraints=0,grouped_expected_caller_void_forward_observed=0,grouped_expected_caller_void_forward_declarations=0,
        grouped_expected_caller_declaration_aliases=0,grouped_expected_caller_alias_prototypes=0;
    std::string grouped_expected_caller_source_status="not-applicable",grouped_expected_caller_source_failure="no-caller-source-role";
    bool grouped_expected_caller_source_demand_observed=false;
    std::size_t grouped_expected_caller_source_pending_rows=0;
    bool grouped_expected_candidate_attempted=false,grouped_expected_candidate_provider_captured=false,
        grouped_expected_candidate_caller_captured=false,grouped_expected_candidate_bridge_observed=false,
        grouped_expected_candidate_preopt_observed=false;
    std::string grouped_expected_candidate_failure="no-candidate";
    bool grouped_expected_candidate_machine_attempted=false,grouped_expected_candidate_machine_completed=false;
    std::string grouped_expected_candidate_machine_failure="no-candidate-machine";
    std::size_t grouped_expected_candidate_machine_abi_functions=0,grouped_expected_candidate_machine_abi_calls=0,grouped_expected_candidate_machine_abi_parameters=0,
        grouped_expected_candidate_machine_abi_returns=0,grouped_expected_candidate_machine_register_arguments=0,grouped_expected_candidate_machine_stack_arguments=0,
        grouped_expected_candidate_machine_stack_argument_bytes=0,grouped_expected_candidate_machine_provider_own_entries=0,grouped_expected_candidate_machine_mir_instructions=0,
        grouped_expected_candidate_machine_retained=0,grouped_expected_candidate_machine_pruned=0;
    bool grouped_expected_candidate_physical_attempted=false,grouped_expected_candidate_physical_observed=false,
        grouped_expected_candidate_physical_exact_image_retained=false;
    std::string grouped_expected_candidate_physical_failure="no-candidate-physical";
    std::size_t grouped_expected_candidate_physical_generic_functions=0,
        grouped_expected_candidate_physical_generic_instructions=0,
        grouped_expected_candidate_physical_generic_bytes=0,
        grouped_expected_candidate_physical_control_hypotheses=0,
        grouped_expected_candidate_physical_provider_functions=0,
        grouped_expected_candidate_physical_provider_echoes=0,
        grouped_expected_candidate_physical_placed_items=0,
        grouped_expected_candidate_physical_decoded_items=0,
        grouped_expected_candidate_physical_elf_bytes=0,
        grouped_expected_candidate_physical_entry_definitions=0,
        grouped_expected_candidate_physical_target_definitions=0,
        grouped_expected_candidate_physical_target_calls=0;
    std::size_t grouped_expected_candidate_provider_definitions=0,grouped_expected_candidate_caller_definitions=0,
        grouped_expected_candidate_owners=0,grouped_expected_candidate_reads=0,grouped_expected_candidate_calls=0;
    std::size_t grouped_expected_caller_source_definitions=0,grouped_expected_caller_source_roles=0,grouped_expected_caller_source_external_providers=0,
        grouped_expected_caller_source_root_demands=0,grouped_expected_caller_source_member_demands=0,grouped_expected_caller_source_distinct_demands=0,
        grouped_expected_caller_source_lists=0,grouped_expected_caller_source_guard_trap_edges=0,grouped_expected_caller_source_functions=0,
        grouped_expected_caller_source_owners=0,grouped_expected_caller_source_guards=0,grouped_expected_caller_source_reads=0,
        grouped_expected_caller_source_returns=0;
    std::size_t enum_declaration_checks=0,enum_enumerator_checks=0,enum_parameter_checks=0,enum_argument_checks=0,enum_comparison_checks=0,enum_lowir_comparisons=0,enum_abi_parameter_checks=0;
    std::size_t wide_range_additions=0,wide_range_lowir_additions=0,wide_range_guard_edges=0;
    std::size_t wide_signed_comparisons=0,wide_signed_lowir_comparisons=0,wide_signed_narrowings=0,wide_signed_lowir_narrowings=0;
    std::size_t wide_signed_literal_negations=0,wide_signed_lowir_literal_negations=0,wide_signed_guard_edges=0;
    std::vector<uint32_t> mutable_bool_symbols;
    struct MutableBoolCall {uint32_t caller,callee,owner;};
    std::vector<MutableBoolCall> mutable_bool_calls;
    std::size_t mutable_bool_parameter_checks=0,mutable_bool_argument_checks=0,mutable_bool_read_checks=0,mutable_bool_write_checks=0;
    std::size_t mutable_bool_lowir_calls=0,mutable_bool_lowir_reads=0,mutable_bool_lowir_writes=0;
    std::vector<uint32_t> array_view_symbols;
    struct ArrayViewCall {uint32_t caller,callee,owner;};
    std::vector<ArrayViewCall> array_view_calls;
    std::vector<std::pair<uint32_t,uint32_t>> array_view_reads;
    std::size_t array_view_parameter_checks=0,array_view_argument_checks=0,array_view_read_checks=0;
    std::size_t array_view_lowir_calls=0,array_view_lowir_reads=0,array_view_owner_cells=0;
    struct TlsIdentity {uint32_t symbol,initial_bits;bool unsigned_value;std::string object_name;std::size_t reads,writes;};
    struct TlsUse {uint32_t function,symbol;std::size_t reads,writes;};
    std::vector<TlsIdentity> tls_identities;
    std::vector<TlsUse> tls_uses;
    std::size_t tls_declaration_checks=0,tls_read_checks=0,tls_write_checks=0,tls_lowir_reads=0,tls_lowir_writes=0;
    std::size_t tls_address_checks=0,tls_physical_regions=0,tls_relocation_checks=0;
    std::size_t array_alias_checks=0,array_layout_checks=0,array_lifetime_checks=0,array_bounds_checks=0,array_read_checks=0,array_write_checks=0,array_physical_regions=0;
    std::uint64_t cfg_nodes = 0, cfg_edges = 0, cfg_work_steps = 0, cfg_edge_work_steps = 0;
    std::uint64_t cfg_rounds = 0, cfg_blocks = 0, cfg_instructions = 0;
    std::uint64_t cfg_schedule_node_steps = 0, cfg_schedule_edge_steps = 0;
    bool parser_source=false,parser_forward=false,parser_cpu=false;
    bool validated_lowir = false, validated_machine = false, validated_object = false, validated_abi=false;
    std::uint64_t abi_functions=0,abi_calls=0,abi_parameter_checks=0,abi_return_checks=0;
    std::uint64_t abi_register_arguments=0,abi_stack_arguments=0,abi_stack_argument_bytes=0;
    std::uint64_t abi_symbol_checks=0,abi_mangled_symbols=0,abi_c_linkage_symbols=0;
    // Actual typed lowering records retained until final object reconciliation.
    struct AbiSymbolIdentity {
        uint32_t symbol;
        std::string name;
        uint8_t kind; // 0 local-only, 1 Itanium encoded, 2 C linkage/entry
        uint8_t binding,visibility;
    };
    std::vector<AbiSymbolIdentity> abi_source_symbols;
    struct InlineConstant { std::string name; uint32_t bits; };
    std::vector<InlineConstant> inline_constants;
    std::size_t inline_constants_verified=0;
    struct InlineExtent { std::string name; uint64_t bits; };
    std::vector<InlineExtent> inline_extents;
    std::size_t inline_extents_verified=0;
    struct InlineTag { std::string name; uint32_t bits; };
    std::vector<InlineTag> inline_tags;
    std::size_t inline_tags_verified=0;
    std::vector<InlineConstant> ordering_values;
    std::vector<InlineConstant> boolean_members;
    std::size_t boolean_members_verified=0;
    std::size_t ordering_verified=0,constant_object_bodies=0,constant_object_absent=0;
    // LOCAL, ungrouped, unsigned LP64 constants, separate from weak COMDAT.
    struct PrivateMask { std::string name; uint64_t bits; };
    std::vector<PrivateMask> private_masks;
    std::size_t private_masks_verified=0;
    struct PrivateUnsigned { std::string name; uint32_t bits; };
    std::vector<PrivateUnsigned> private_unsigned;
    std::size_t private_unsigned_verified=0;
    std::uint64_t machine_functions=0, machine_instructions=0, machine_code_bytes=0, machine_branch_checks=0;
    std::uint64_t machine_relocation_checks=0, machine_section_checks=0, machine_symbol_checks=0;
    std::uint64_t machine_mir_instructions=0, machine_pruned_functions=0, object_bytes=0;
    std::size_t source_functions_checked = 0, constant_only_functions = 0, unused_inline_enum_functions = 0;
    // Actual function records associated with a checked source entity. Never
    // serialized as a count-only substitute for LowIR body verification.
    std::vector<uint32_t> runtime_function_indices;
    std::size_t statements = 0, expressions = 0, returns = 0, reference_bindings = 0, builtin_declarations_skipped = 0;
    std::size_t initialized_functions = 0;
    std::size_t initialization_partitions = 0, closed_alias_reads = 0;
    std::size_t type_identity_checks = 0, lookup_identity_checks = 0;
    std::size_t conversion_checks = 0, selected_call_checks = 0;
    std::size_t template_instance_checks = 0, template_call_checks = 0, template_instance_reuses = 0;
    std::size_t constraint_selection_checks = 0, specialization_checks = 0, normalized_constraint_selection_checks = 0;
    std::size_t constant_value_checks = 0, constant_call_checks = 0;
    std::size_t runtime_function_checks=0,runtime_call_checks=0,noexcept_function_checks=0,noexcept_expression_checks=0;
    std::size_t sdk_inert_type_alias_checks=0,sdk_header_inputs=0;
    std::size_t sdk_inert_opaque_alias_checks=0,sdk_inert_opaque_forward_checks=0,sdk_inert_opaque_demand_checks=0;
    std::size_t enum_bitwise_declaration_checks=0;
    std::size_t byte_bridge_declaration_checks=0,byte_service_class_checks=0,byte_service_declaration_checks=0;
    bool borrowed_table_absent=false;
    std::size_t borrowed_table_uses=0;
    std::size_t unused_terminators=0,absent_terminators=0;
    std::size_t dormant_view_methods=0,absent_view_methods=0,dormant_view_failure_calls=0;
    std::size_t dormant_text_fold_functions=0,dormant_text_fold_edges=0,dormant_text_fold_absent=0;
    std::size_t dormant_scalar_projections=0,dormant_scalar_absent=0;
    std::size_t dormant_adapter_functions=0,dormant_adapter_edges=0,dormant_adapter_roots=0,dormant_adapter_absent=0;
    std::size_t dormant_string_functions=0,dormant_string_limits=0,dormant_string_absent=0;
    std::size_t dormant_string_edges=0,dormant_string_incoming=0,dormant_string_roots=0;
    std::size_t dormant_float_functions=0,dormant_float_edges=0,dormant_float_absent=0;
    std::size_t dormant_decimal_methods=0,absent_decimal_methods=0;
    std::size_t inline_owner_functions=0,inline_owner_absent=0,inline_owner_classes=0;
    std::size_t inline_owner_instances=0,inline_owner_calls=0;
    std::size_t dormant_predicates=0,dormant_predicates_not_lowered=0;
    std::size_t dormant_enum_unions=0,dormant_enum_points=0,dormant_enum_ranges=0,dormant_guarded_reads=0;
    std::size_t dormant_search_functions=0,dormant_search_edges=0,dormant_search_not_lowered=0;
    std::size_t dormant_exception_functions=0,dormant_exception_edges=0,dormant_exception_not_lowered=0;
    std::size_t dormant_throw_helpers=0,dormant_throw_constructors=0,dormant_throw_absent=0;
    std::size_t dormant_count_functions=0,dormant_count_edges=0,dormant_count_links=0;
    std::size_t dormant_count_atomics=0,dormant_count_callbacks=0,dormant_count_not_lowered=0,dormant_count_limit_absent=0;
    std::size_t dormant_shared_functions=0,dormant_shared_forms=0,dormant_shared_requests=0;
    std::size_t dormant_shared_alias_requests=0,dormant_shared_not_lowered=0;
    std::size_t dormant_unique_functions=0,dormant_unique_formations=0,dormant_unique_keys=0,dormant_unique_not_lowered=0;
    std::size_t dormant_text_relays=0,dormant_text_relays_absent=0;
    std::size_t dormant_text_bridges=0,dormant_text_bridges_absent=0;
    std::size_t dormant_text_functions=0,dormant_text_tables=0,dormant_text_calls=0,dormant_text_literals=0;
    std::size_t dormant_text_not_lowered=0,dormant_text_tables_not_lowered=0,dormant_text_callees_not_lowered=0;
    std::size_t static_member_class_checks=0,static_member_declaration_checks=0,static_member_body_checks=0,
        static_member_runtime_calls=0,static_member_demand_checks=0,static_member_abi_checks=0,
        static_member_constant_only_checks=0,static_member_lowir_calls=0,static_member_lowir_work=0;
    uint64_t integer_rule_functions=0,integer_rule_checks=0,integer_rule_proved=0,integer_rule_work_steps=0,integer_rule_state_cells=0;
    uint64_t shared_loan_checks=0,exclusive_loan_checks=0,lexical_loan_ends=0,mutable_alias_writes=0;
    std::vector<NativeStrictDiagnostic> findings;
    // Distinct actual same-Program scoped authority, never scalar summaries.
    NativeProgramGroupedOwnership grouped_expected_ownership;
    std::vector<NativeStrictDiagnostic> grouped_expected_discharged;
    bool grouped_expected_final_accepted() const {
        return !provisional_runtime&&grouped_expected_ownership.observed()&&findings.empty()&&
            grouped_expected_discharged.size()==7&&grouped_expected_candidate_preopt_observed&&
            grouped_expected_candidate_machine_completed&&grouped_expected_candidate_physical_observed&&
            grouped_expected_candidate_physical_exact_image_retained&&
            validated_lowir&&validated_machine&&validated_object&&validated_abi&&
            object_bytes==grouped_expected_ownership.bytes();
    }

    // Generated aggregate helpers count only as generated code in the
    // function ledger. The original source count remains independently usable.
    struct IntegralSummary {
        std::size_t source_functions=0;
        std::size_t source_inputs=0;
        std::size_t source_outputs=0;
        std::size_t source_calls=0;
        std::size_t source_aggregates=0;
        std::size_t source_forwarded=0;
        std::size_t source_switches=0;
        std::size_t source_cases=0;
        std::size_t source_operations=0;
        std::size_t source_returns=0;
        std::size_t source_assignments=0;
        std::size_t lowir_functions=0;
        std::size_t lowir_inputs=0;
        std::size_t lowir_record_inputs=0;
        std::size_t lowir_outputs=0;
        std::size_t lowir_calls=0;
        std::size_t lowir_arguments=0;
        std::size_t lowir_aggregate_calls=0;
        std::size_t lowir_output_calls=0;
        std::size_t lowir_switches=0;
        std::size_t lowir_cases=0;
        std::size_t lowir_copies=0;
        std::size_t lowir_output_checks=0;
        std::size_t lowir_divisions=0;
        std::size_t lowir_left_shifts=0;
        std::size_t lowir_right_shifts=0;
        std::size_t lowir_operations=0;
        std::size_t lowir_work=0;
        std::size_t lowir_branches=0;
        std::size_t lowir_returns=0;
        std::size_t machine_functions=0;
        std::size_t machine_aggregate_entries=0;
        std::size_t machine_aggregate_calls=0;
        std::size_t machine_word_outputs=0;
        std::size_t machine_pair_outputs=0;
        std::size_t machine_output_copies=0;
        std::size_t machine_output_stores=0;
        std::size_t machine_divisions=0;
        std::size_t machine_left_shifts=0;
        std::size_t machine_right_shifts=0;
        std::size_t machine_jump_tables=0;
        std::size_t machine_table_entries=0;
        std::size_t machine_table_padding_bytes=0;
        std::size_t machine_entries=0;
        std::size_t machine_arguments=0;
        std::size_t machine_results=0;
        std::size_t machine_returns=0;
        std::size_t machine_copies=0;
        bool verified=false;
        bool operator==(const IntegralSummary&) const=default;
    } integral;
    StrictParserLedger parser_unit;
    bool parser_machine_proved() const {
        const auto& g=parser_unit;
        if(parser_forward)return !parser_source&&parser_cpu&&g.verified&&g.caller&&
            g.functions.size()==1&&g.tests.empty()&&g.spelling.empty()&&!g.external.empty()&&
            !g.machine_literals&&g.literals.empty()&&g.references.size()==1&&g.machine_calls==1&&
            functions==1&&machine_functions==1&&!machine_pruned_functions&&runtime_call_checks==1&&
            abi_calls==1&&abi_functions==1&&abi_symbol_checks==1&&abi_mangled_symbols==1&&
            !abi_c_linkage_symbols&&!abi_stack_arguments&&!abi_stack_argument_bytes&&
            abi_register_arguments==4&&abi_parameter_checks==4&&abi_return_checks==3;
        if(!parser_source)return g==StrictParserLedger{};
        if(!parser_cpu||!g.verified||g.caller||g.functions.size()!=7||g.tests.empty()||
           g.tests.size()>256||g.spelling.size()<2||g.spelling.size()>65||
           !g.external.empty()||!g.machine_literals||g.literals.empty()||g.literals.size()>g.machine_literals||
           g.machine_calls!=abi_calls||g.machine_calls!=runtime_call_checks||
           g.references.size()!=g.machine_calls+g.machine_literals||machine_pruned_functions||
           machine_functions!=7||functions!=7||abi_functions!=7||abi_symbol_checks!=7||
           abi_mangled_symbols!=7||abi_c_linkage_symbols||abi_stack_arguments||abi_stack_argument_bytes||
           abi_register_arguments!=abi_parameter_checks)return false;
        std::size_t words=0;
        for(const auto& t:g.tests)if(t.enum_value!=UINT32_MAX)++words;
        return words&&g.machine_calls==4+g.tests.size()+words&&
            g.machine_literals==g.tests.size()-words+g.spelling.size();
    }
    NativeByteLedger byte_unit;
    bool byte_unit_source_proved() const {
        const auto& g=byte_unit;
        if(!g.source_functions)return g==NativeByteLedger{};
        return !provisional_runtime&&!empty_translation_unit&&!pair.functions&&!integral.source_functions&&
            inline_tags.empty()&&boolean_members.empty()&&ordering_values.empty()&&inline_constants.empty()&&inline_extents.empty()&&private_masks.empty()&&
            g.source_functions<64&&g.source_functions+1==functions&&functions==g.lowir_functions&&
            g.source_inputs+7==g.lowir_inputs&&g.source_aggregates&&g.source_aggregates==g.lowir_aggregate_calls&&
            g.source_calls+g.source_aggregates==g.lowir_calls&&g.source_switches==g.lowir_switches&&
            g.source_cases==g.lowir_cases&&g.source_literals&&g.source_literals==g.lowir_literals&&
            g.lowir_literal_bytes<=65536&&g.lowir_literal_bytes>=2*g.lowir_literals&&
            g.source_returns>=g.source_functions&&g.lowir_returns>=g.source_returns+1&&
            g.lowir_field_writes==6&&g.lowir_record_calls&&g.lowir_record_calls==g.lowir_copies&&
            g.lowir_field_reads>=g.lowir_copies;
    }
    bool byte_unit_machine_proved() const {
        const auto& g=byte_unit;
        if(!g.source_functions)return g==NativeByteLedger{};
        return g.verified&&g.machine_functions==g.lowir_functions&&g.machine_functions==machine_functions&&
            !machine_pruned_functions&&g.machine_groups&&g.machine_groups<=g.source_functions&&
            g.machine_calls==g.lowir_calls&&g.machine_calls==abi_calls&&g.machine_literals==g.lowir_literals&&
            g.machine_literal_bytes==g.lowir_literal_bytes&&g.machine_functions==g.functions.size()&&
            g.machine_calls+g.machine_literals==g.references.size()&&!g.literals.empty()&&
            abi_parameter_checks==g.lowir_inputs+g.lowir_arguments&&
            abi_stack_arguments==g.lowir_aggregate_calls+1;
    }
    bool integral_source_proved() const {
        const auto& g=integral;
        if(!g.source_functions)return g==IntegralSummary{};
        return !provisional_runtime&&!empty_translation_unit&&!pair.functions&&
            g.source_functions+1==functions&&functions==g.lowir_functions&&
            g.source_inputs+3==g.lowir_inputs&&g.source_outputs&&g.source_outputs+1==g.lowir_outputs&&
            g.source_aggregates&&g.source_aggregates==g.lowir_aggregate_calls&&
            g.source_calls+g.source_aggregates==g.lowir_calls&&g.source_forwarded==g.lowir_output_calls&&
            g.source_switches==g.lowir_switches&&g.source_cases==g.lowir_cases&&
            g.lowir_output_checks>=g.lowir_outputs&&g.lowir_arguments>=g.lowir_calls&&
            g.lowir_operations==g.source_operations&&g.lowir_work&&g.source_returns>=g.source_functions&&
            g.source_assignments>=g.source_outputs&&g.lowir_returns>=g.source_returns+1;
    }
    bool integral_machine_proved() const {
        const auto& g=integral;
        if(!g.source_functions)return g==IntegralSummary{};
        return g.verified&&g.machine_functions==g.lowir_functions&&g.machine_functions==machine_functions&&
            !machine_pruned_functions&&g.machine_aggregate_entries==1&&
            g.machine_aggregate_calls==g.lowir_aggregate_calls&&g.lowir_calls==abi_calls&&
            g.machine_word_outputs+g.machine_pair_outputs==g.source_outputs&&
            g.machine_divisions==g.lowir_divisions&&g.machine_left_shifts==g.lowir_left_shifts&&
            g.machine_right_shifts==g.lowir_right_shifts&&g.machine_entries==g.lowir_record_inputs&&
            g.machine_jump_tables<=g.lowir_switches&&g.machine_table_entries<=g.lowir_cases&&
            g.machine_output_copies+g.machine_output_stores>=g.source_outputs;
    }

    // The pair observation is optional. No synthetic slots are credited to
    // scalar or empty units. Counts are published only for this scope, after
    // checking individual retained symbols against their physical transfers.
    struct PairSummary {
        std::size_t records=0,functions=0,inputs=0,calls=0,arguments=0,results=0,result_functions=0;
        std::size_t lowir_functions=0,lowir_inputs=0,lowir_calls=0,lowir_arguments=0,lowir_results=0,
            lowir_returns=0,lowir_copies=0,padded_copies=0,field_copies=0;
        std::size_t retained=0,pruned=0,machine_entries=0,machine_arguments=0,machine_calls=0,
            machine_results=0,machine_returns=0,machine_copies=0;
        bool verified=false;
        bool operator==(const PairSummary&) const=default;
    } pair;
    bool pair_source_proved() const {
        if(!pair.functions)return pair==PairSummary{};
        return !empty_translation_unit&&!provisional_runtime&&pair.records&&pair.functions<=functions&&
            pair.functions==pair.lowir_functions&&pair.inputs>=pair.functions&&pair.inputs==pair.lowir_inputs&&
            pair.calls==pair.lowir_calls&&pair.calls<=pair.arguments&&pair.arguments==pair.lowir_arguments&&
            pair.results<=pair.calls&&pair.results==pair.lowir_results&&pair.result_functions<=pair.functions&&
            pair.result_functions<=pair.lowir_returns&&(!pair.lowir_returns||pair.result_functions)&&
            pair.lowir_copies>=pair.lowir_inputs&&pair.padded_copies<=pair.lowir_copies;
    }
    bool pair_machine_proved() const {
        if(!pair.functions)return pair==PairSummary{};
        return pair.verified&&pair.retained<=machine_functions&&pair.pruned<=machine_pruned_functions&&
            pair.retained+pair.pruned==pair.functions&&pair.calls<=abi_calls&&
            pair.inputs+pair.arguments<=abi_parameter_checks&&
            pair.machine_entries>=pair.retained&&pair.machine_entries<=pair.inputs&&
            pair.machine_arguments<=pair.arguments&&pair.machine_calls<=pair.calls&&
            pair.machine_results<=pair.results&&pair.machine_returns<=pair.lowir_returns&&
            (pair.pruned||(pair.machine_entries==pair.inputs&&pair.machine_arguments==pair.arguments&&
              pair.machine_calls==pair.calls&&pair.machine_results==pair.results&&
              pair.machine_returns==pair.lowir_returns));
    }


    // An empty unit proves absence at each layer. No synthetic function,
    // CFG node, ABI check or machine instruction is credited to this path.
    bool empty_translation_unit=false, empty_lowir=false, empty_object=false;
    bool empty_source_proved() const {
        return empty_translation_unit && empty_lowir && validated_lowir &&
            !functions && !source_functions_checked && !constant_only_functions && !unused_inline_enum_functions &&
            !initialized_functions && !statements && !expressions && !returns &&
            !cfg_nodes && !cfg_blocks && !cfg_instructions && runtime_function_indices.empty() &&
            abi_source_symbols.empty() && tls_identities.empty();
    }
    bool empty_machine_proved() const {
        return empty_source_proved() && empty_object && object_bytes &&
            !machine_functions && !machine_instructions && !machine_code_bytes &&
            !machine_mir_instructions && !machine_pruned_functions &&
            !machine_relocation_checks && !machine_branch_checks && !abi_functions &&
            !abi_symbol_checks && !abi_calls && !abi_return_checks && !provisional_runtime;
    }
    bool source_accepted() const { return findings.empty() &&
        (parser_forward?(!parser_source&&parser_cpu&&functions==1&&!dormant_adapter_functions&&
            dormant_text_relays==2&&!byte_unit.source_functions&&!integral.source_functions&&!pair.functions&&
            dormant_text_functions==3&&dormant_string_functions==150&&dormant_text_bridges==2):
         parser_source?(parser_cpu&&functions==7&&!dormant_adapter_functions&&
            !dormant_text_relays&&!byte_unit.source_functions&&!integral.source_functions&&!pair.functions&&
            dormant_text_functions==2&&dormant_string_functions==148&&dormant_text_bridges==2):!parser_cpu) &&
        byte_unit_source_proved() && integral_source_proved() && pair_source_proved() && (empty_translation_unit ? empty_source_proved() : functions != 0) &&
        initialized_functions == functions &&
        ((!dormant_throw_helpers&&!dormant_throw_constructors&&!dormant_throw_absent)||
         (!empty_translation_unit&&dormant_throw_helpers==1&&dormant_throw_constructors==1&&dormant_throw_absent==2)) &&
        ((!dormant_count_functions&&!dormant_count_edges&&!dormant_count_links&&!dormant_count_atomics&&
          !dormant_count_callbacks&&!dormant_count_not_lowered&&!dormant_count_limit_absent)||
         (!empty_translation_unit&&dormant_count_functions==12&&dormant_count_edges==9&&
          dormant_count_links==8&&dormant_count_atomics==4&&dormant_count_callbacks==2&&
          dormant_count_not_lowered==12&&dormant_count_limit_absent==1)) &&
        ((!dormant_shared_functions&&!dormant_shared_forms&&!dormant_shared_requests&&
          !dormant_shared_alias_requests&&!dormant_shared_not_lowered)||
         (!empty_translation_unit&&dormant_count_functions==12&&dormant_shared_functions==71&&
          dormant_shared_forms==15&&dormant_shared_requests==53&&dormant_shared_alias_requests==11&&
          dormant_shared_not_lowered==71)) &&
        ((!dormant_unique_functions&&!dormant_unique_formations&&!dormant_unique_keys&&!dormant_unique_not_lowered)||
         (!empty_translation_unit&&dormant_unique_functions==36&&dormant_unique_formations==8&&
          dormant_unique_keys==10&&dormant_unique_not_lowered==36)) &&
        ((!dormant_exception_functions&&!dormant_exception_edges&&!dormant_exception_not_lowered)||
         (!empty_translation_unit&&dormant_exception_functions==21&&dormant_exception_edges==11&&
          dormant_exception_not_lowered==21)) &&
        ((!dormant_search_functions&&!dormant_search_edges&&!dormant_search_not_lowered)||
         (!empty_translation_unit&&dormant_search_functions==8&&dormant_search_edges==5&&dormant_search_not_lowered==8)) &&
        (borrowed_table_absent?(!empty_translation_unit&&borrowed_table_uses==2):!borrowed_table_uses)&&
        unused_terminators==absent_terminators&&(!empty_translation_unit||!unused_terminators)&&
        ((!dormant_adapter_functions&&!dormant_adapter_edges&&!dormant_adapter_roots&&!dormant_adapter_absent)||
         (dormant_adapter_functions==12&&dormant_adapter_edges==12&&dormant_adapter_roots==7&&
          dormant_adapter_absent==12&&dormant_string_functions==150)) &&
        ((!dormant_string_functions&&!dormant_string_limits&&!dormant_string_absent&&!dormant_string_edges&&
          !dormant_string_incoming&&!dormant_string_roots&&dormant_float_functions!=20)||
         (!empty_translation_unit&&dormant_string_functions==(parser_source?148u:150u)&&dormant_string_limits==2&&
          dormant_string_absent==dormant_string_functions+2&&dormant_string_edges==325&&
          dormant_string_incoming==(dormant_adapter_functions?277u:parser_source?275u:273u)&&
          dormant_string_roots==((dormant_adapter_functions||parser_source)?26u:24u)&&
          dormant_throw_helpers==1&&dormant_float_functions==20&&
          dormant_decimal_methods>=100&&dormant_view_methods>=37&&inline_owner_classes>=2)) &&
        ((!dormant_text_fold_functions&&!dormant_text_fold_edges&&!dormant_text_fold_absent)||
         (!empty_translation_unit&&dormant_text_fold_functions==2&&dormant_text_fold_edges==1&&
          dormant_text_fold_absent==dormant_text_fold_functions)) &&
        ((!dormant_scalar_projections&&!dormant_scalar_absent)||
         (!empty_translation_unit&&(dormant_scalar_projections==4||dormant_scalar_projections==5)&&
          dormant_scalar_absent==dormant_scalar_projections)) &&
        ((!dormant_float_functions&&!dormant_float_edges&&!dormant_float_absent)||
         (!empty_translation_unit&&dormant_float_functions==19&&dormant_float_edges==18&&
          dormant_float_absent==19)||
         (!empty_translation_unit&&dormant_float_functions==20&&dormant_float_edges==20&&
          dormant_float_absent==20&&dormant_decimal_methods>=47&&dormant_view_methods>=9)) &&
        dormant_decimal_methods==absent_decimal_methods&&dormant_decimal_methods<=4096&&
        (!empty_translation_unit||!dormant_decimal_methods)&&
        dormant_view_methods==absent_view_methods&&dormant_view_methods<=4096&&
        (!empty_translation_unit||!dormant_view_methods)&&
        (!dormant_view_failure_calls||(dormant_view_methods&&unused_terminators&&
            dormant_view_failure_calls<=254*unused_terminators))&&
        inline_owner_absent==inline_owner_functions&&
        ((!inline_owner_functions&&!inline_owner_classes&&!inline_owner_calls&&!inline_owner_instances)||
         (!empty_translation_unit&&inline_owner_classes&&inline_owner_functions<=4096&&
          inline_owner_instances<=inline_owner_calls&&inline_owner_calls<=(1u<<19)&&
          inline_owner_classes+inline_owner_instances<inline_owner_functions))&&
        (!empty_translation_unit||!dormant_predicates) &&
        dormant_predicates==dormant_predicates_not_lowered&&dormant_guarded_reads%2==0&&
        dormant_predicates==dormant_enum_unions+dormant_guarded_reads/2&&
        dormant_enum_points+dormant_enum_ranges>=2*dormant_enum_unions&&
        dormant_enum_points+dormant_enum_ranges<=64*dormant_enum_unions&&
        dormant_text_relays==dormant_text_relays_absent&&
        (!dormant_text_relays||(dormant_text_relays<=2&&dormant_text_functions==3))&&
        dormant_text_bridges==dormant_text_bridges_absent&&
        (!dormant_text_bridges||(dormant_text_bridges==2&&dormant_text_functions==(parser_source?2u:3u)&&byte_service_class_checks))&&
        ((!dormant_text_functions&&!dormant_text_tables&&!dormant_text_calls&&!dormant_text_literals&&
          !dormant_text_not_lowered&&!dormant_text_tables_not_lowered&&!dormant_text_callees_not_lowered)||
         (!empty_translation_unit&&dormant_text_functions==(parser_source?2u:3u)&&dormant_text_tables==2&&dormant_text_calls==4&&
          dormant_text_literals>=7&&dormant_text_literals<=195&&dormant_text_not_lowered==dormant_text_functions&&
          dormant_text_tables_not_lowered==2&&dormant_text_callees_not_lowered==2)) &&
        functions + constant_only_functions + unused_inline_enum_functions == source_functions_checked + (integral.source_functions||byte_unit.source_functions?1u:0u) &&
        validated_lowir && cfg_nodes >= functions && cfg_work_steps >= cfg_nodes &&
        empty_storage_slots==empty_storage_lifetimes && empty_storage_clears<=empty_storage_slots &&
        (!empty_storage_slots||(!empty_translation_unit&&empty_storage_slots==1&&
          object_layout_checks&&object_lifetime_checks)) &&
        (!object_memory_regions || ((object_layout_checks||array_layout_checks) && (object_lifetime_checks||array_lifetime_checks))) &&
        union_physical_regions<=union_lifetime_checks &&
        wide_record_enum_regions+wide_record_u64_regions<=object_memory_regions &&
        wide_record_layout_checks<=object_layout_checks && wide_record_lifetime_checks<=object_lifetime_checks &&
        (!mixed_union_concrete_checks||mixed_union_pattern_checks)&&(!mixed_union_lifetime_checks||mixed_union_concrete_checks)&&
        mixed_union_lifetime_checks<=object_lifetime_checks&&mixed_union_value_lifetimes<=mixed_union_lifetime_checks&&
        mixed_union_error_lifetimes==mixed_union_lifetime_checks-mixed_union_value_lifetimes&&
        mixed_union_value_regions==mixed_union_value_lifetimes&&mixed_union_error_enum_regions==mixed_union_error_lifetimes&&
        mixed_union_error_u64_regions==mixed_union_error_lifetimes&&mixed_union_reads<=object_field_reads&&
        mixed_union_value_regions<=object_memory_regions&&
        mixed_union_error_enum_regions<=object_memory_regions-mixed_union_value_regions&&
        mixed_union_error_u64_regions<=object_memory_regions-mixed_union_value_regions-mixed_union_error_enum_regions&&
        mixed_union_nested_projections>=mixed_union_error_enum_regions&&
        mixed_union_nested_projections-mixed_union_error_enum_regions>=mixed_union_error_u64_regions&&
        wide_record_reads+wide_record_writes<=member_access_checks &&
        union_physical_regions<=object_memory_regions && array_physical_regions<=object_memory_regions &&
        array_bounds_checks==array_read_checks+array_write_checks &&
        tls_read_checks==tls_lowir_reads && tls_write_checks==tls_lowir_writes &&
        tls_address_checks==tls_lowir_reads+tls_lowir_writes &&
        byte_read_checks<=array_read_checks && byte_write_checks<=array_write_checks &&
        byte_physical_regions<=array_physical_regions; }
    bool checked_body_and_object() const { return parser_machine_proved() && byte_unit_machine_proved() && integral_machine_proved() && pair_machine_proved() && !unexpected_lowir_pending && !expected_provider_preopt_pending &&
        ((!unexpected_lowir_plans&&!unexpected_machine_verified&&!unexpected_machine_functions)||
         (unexpected_machine_verified&&unexpected_lowir_plans==1&&unexpected_lowir_regions==4&&
          unexpected_lowir_loads==2&&unexpected_lowir_stores==2&&unexpected_lowir_getter_reads==2&&unexpected_lowir_compares==2&&
          unexpected_machine_functions==1&&unexpected_machine_regions==4&&unexpected_machine_loads==2&&
          unexpected_machine_stores==4&&unexpected_machine_compares==2&&unexpected_machine_branches==4&&
          unexpected_machine_returns_checked==3&&unexpected_machine_bytes==machine_code_bytes&&
          unexpected_machine_instructions==machine_instructions&&validated_lowir&&validated_machine&&validated_abi&&validated_object&&
          abi_functions==1&&machine_functions==1&&functions==1)) && source_accepted() &&
        array_view_symbols.size()==array_view_parameter_checks&&array_view_calls.size()==array_view_argument_checks&&
        array_view_reads.size()==array_view_read_checks&&array_view_lowir_calls==array_view_argument_checks&&
        array_view_lowir_reads==array_view_read_checks&&array_view_owner_cells/4==array_view_argument_checks&&array_view_owner_cells%4==0&&
        mutable_bool_symbols.size()==mutable_bool_parameter_checks&&
        mutable_bool_calls.size()==mutable_bool_argument_checks&&mutable_bool_lowir_calls==mutable_bool_argument_checks&&
        mutable_bool_lowir_reads==mutable_bool_read_checks&&mutable_bool_lowir_writes==mutable_bool_write_checks &&
        wide_comparisons==wide_lowir_comparisons&&wide_subtractions==wide_lowir_subtractions &&
        wide_narrowings==wide_lowir_narrowings&&(!wide_narrowings||wide_narrow_guard_edges) &&
        wide_additions==wide_lowir_additions&&(!wide_additions||wide_addition_guard_edges>=2) &&
        inert_record_embedded_fields<=inert_record_field_checks&&inert_record_embedded_bytes>=inert_record_embedded_fields&&
        inert_record_embedded_bytes<=4096*inert_record_embedded_fields&&
        inert_record_bytes==inert_record_field_checks-inert_record_embedded_fields+inert_record_embedded_bytes&&
        inert_record_declaration_checks<=inert_record_field_checks&&
        selector_not_lowered==selector_functions&&selector_calls>=selector_edges&&
        selector_functions+selector_initializers+selector_calls<=selector_expressions&&
        (!(sdk_inert_opaque_alias_checks||sdk_inert_opaque_forward_checks)||sdk_inert_opaque_demand_checks)&&
        byte_service_class_checks<=static_member_class_checks&&byte_service_class_checks<=byte_service_declaration_checks&&
        byte_service_declaration_checks<=static_member_declaration_checks&&
        static_member_class_checks<=static_member_declaration_checks&&static_member_body_checks<=static_member_declaration_checks&&
        static_member_body_checks==static_member_abi_checks+static_member_constant_only_checks&&static_member_runtime_calls==static_member_lowir_calls&&
        type_only_template_alias_checks<=type_only_template_checks&&
        type_only_template_checks-type_only_template_alias_checks==type_only_selector_empty_primary_checks&&
        type_only_template_partial_checks<=type_only_template_checks&&
        same_type_partial_checks<=same_type_primary_checks&&same_type_concrete_checks==same_type_value_checks&&
        (!same_type_concrete_checks||same_type_partial_checks)&&
        cv_composition_result_checks<=cv_composition_concrete_checks&&
        (!(cv_composition_concrete_checks||cv_composition_forward_checks)||cv_composition_pattern_checks)&&
        unary_type_primary_checks==unary_type_partial_checks&&unary_type_concrete_checks==unary_type_value_checks&&
        (!unary_type_concrete_checks||unary_type_primary_checks)&&unary_const_checks<=unary_type_concrete_checks&&
        unary_lvalue_checks<=unary_type_concrete_checks-unary_const_checks&&
        unary_rvalue_checks<=unary_type_concrete_checks-unary_const_checks-unary_lvalue_checks&&
        unary_pointer_checks==unary_type_concrete_checks-unary_const_checks-unary_lvalue_checks-unary_rvalue_checks&&
        pointer_delegate_concrete_checks==pointer_delegate_cv_checks&&pointer_delegate_concrete_checks==pointer_delegate_impl_checks&&
        pointer_delegate_concrete_checks==pointer_delegate_value_checks&&(!pointer_delegate_concrete_checks||pointer_delegate_pattern_checks)&&
        remove_pointer_concrete_checks==remove_pointer_cv_checks&&remove_pointer_concrete_checks==remove_pointer_predicate_checks&&
        remove_pointer_concrete_checks==remove_pointer_impl_checks&&remove_pointer_concrete_checks==remove_pointer_selector_checks&&
        remove_pointer_result_checks<=remove_pointer_concrete_checks&&(!remove_pointer_forward_checks||remove_pointer_pattern_checks)&&
        (!remove_pointer_concrete_checks||remove_pointer_pattern_checks)&&
        trivial_copy_concrete_checks==trivial_copy_fold_checks&&trivial_copy_concrete_checks==trivial_copy_value_checks&&
        (!trivial_copy_concrete_checks||trivial_copy_pattern_checks)&&
        trivial_copy_forward_value_checks==trivial_copy_forward_fold_checks&&trivial_copy_forward_value_checks==trivial_copy_forward_member_checks&&
        (!trivial_copy_forward_value_checks||trivial_copy_forward_pattern_checks)&&
        expected_alternative_assert_checks/5==expected_alternative_concrete_checks&&expected_alternative_assert_checks%5==0&&
        expected_alternative_value_checks==expected_alternative_concrete_checks&&
        (!expected_alternative_concrete_checks||expected_alternative_pattern_checks)&&
        expected_alternative_assert_consumed/2+expected_alternative_assert_consumed%2<=expected_alternative_concrete_checks&&
        expected_alternative_value_consumed<=expected_alternative_concrete_checks&&
        !expected_alternative_assert_demands&&!expected_alternative_value_demands&&
        unexpected_constraint_complete_suffixes==unexpected_constraint_observations&&
        unexpected_constraint_consumed<=unexpected_constraint_observations&&
        unexpected_constraint_new_demands==unexpected_constraint_consumed&&
        unexpected_constraint_new_selected==unexpected_constraint_consumed&&
        !unexpected_constraint_new_other&&!unexpected_constraint_remaining&&
        !unexpected_constraint_prior_demands&&!unexpected_constraint_prior_storage_reads&&
        !unexpected_constraint_final_demands&&!unexpected_constraint_final_storage_reads&&
        // The former diagnostic-only enrollment remained forbidden even
        // after exact preopt and physical witness verification. Only that
        // complete one-owner source/LowIR/machine/ABI/ELF path can now
        // reconcile a nonzero enrollment. The zero case and every other
        // final acceptance conjunct remain unchanged.
        (!unexpected_source_enrollments||
         (unexpected_source_enrollments==1&&unexpected_constraint_observations==1&&
          unexpected_constraint_consumed==1&&unexpected_source_layouts==1&&
          unexpected_source_constructors==1&&unexpected_source_getters==1&&unexpected_source_initialized==1&&
          unexpected_source_guides==1&&unexpected_source_destinations==1&&unexpected_source_reads==2&&
          unexpected_source_guide_declarations==1&&unexpected_source_guide_selections==1&&unexpected_source_demands==2&&
          unexpected_source_rule_primaries==1&&unexpected_source_rule_guides==1&&unexpected_source_rule_aliases==2&&
          unexpected_source_rule_owners==1&&unexpected_source_rule_reads==2&&
          !unexpected_lowir_pending&&unexpected_lowir_plans==1&&unexpected_lowir_regions==4&&
          unexpected_lowir_loads==2&&unexpected_lowir_stores==2&&unexpected_lowir_getter_reads==2&&unexpected_lowir_compares==2&&
          source_functions_checked==1&&functions==1&&initialized_functions==1&&!constant_only_functions&&
          object_memory_regions==4&&object_field_reads==4&&object_field_writes==4&&
          wide_record_layout_checks==1&&wide_record_lifetime_checks==1&&wide_record_enum_fields==1&&
          wide_record_u64_fields==1&&wide_record_enum_regions==1&&wide_record_u64_regions==1&&mixed_union_nested_projections==4&&
          cfg_blocks==7&&cfg_instructions==38&&cfg_nodes==39&&cfg_edges==38&&
          cfg_work_steps>=cfg_nodes&&cfg_edge_work_steps>=cfg_edges&&
          integer_rule_functions==1&&integer_rule_checks==2&&integer_rule_proved==2&&
          enum_comparison_checks==1&&enum_lowir_comparisons==1&&wide_comparisons==1&&wide_lowir_comparisons==1&&
          unexpected_machine_verified&&unexpected_machine_symbol!=UINT32_MAX&&
          unexpected_machine_functions==1&&unexpected_machine_regions==4&&unexpected_machine_loads==2&&
          unexpected_machine_stores==4&&unexpected_machine_compares==2&&unexpected_machine_branches==4&&
          unexpected_machine_returns_checked==3&&unexpected_machine_bytes==machine_code_bytes&&
          unexpected_machine_instructions==machine_instructions&&machine_functions==1&&machine_branch_checks==4&&
          abi_functions==1&&abi_symbol_checks==1&&!abi_calls&&!abi_parameter_checks&&
          validated_lowir&&validated_machine&&validated_abi&&validated_object))&&
        reference_or_operand_checks/2==reference_or_concrete_checks&&reference_or_operand_checks%2==0&&
        reference_or_value_checks==reference_or_concrete_checks&&(!reference_or_concrete_checks||reference_or_pattern_checks)&&
        enum_comparison_checks==enum_lowir_comparisons+unused_inline_enum_functions&&
        enum_parameter_checks==enum_abi_parameter_checks+unused_inline_enum_functions&&
        (!enum_parameter_checks||enum_declaration_checks)&&
        wide_range_additions==wide_range_lowir_additions&&(!wide_range_additions||wide_range_guard_edges>=3) &&
        wide_signed_comparisons==wide_signed_lowir_comparisons&&wide_signed_narrowings==wide_signed_lowir_narrowings&&
        wide_signed_literal_negations==wide_signed_lowir_literal_negations&&(!wide_signed_narrowings||wide_signed_guard_edges>=2) &&
        integer_rule_functions<=functions && integer_rule_checks==integer_rule_proved &&
        (!integer_rule_functions || (integer_rule_checks&&integer_rule_work_steps&&integer_rule_state_cells)) &&
        (!mutable_alias_writes || exclusive_loan_checks) && validated_machine && validated_object && validated_abi &&
        inline_constants_verified==inline_constants.size() && inline_constants_verified<=constant_value_checks &&
        private_masks_verified==private_masks.size() && private_masks_verified<=constant_value_checks-inline_constants_verified &&
        private_unsigned_verified==private_unsigned.size() &&
        private_unsigned_verified<=constant_value_checks-inline_constants_verified-private_masks_verified &&
        inline_tags_verified==inline_tags.size() &&
        inline_tags_verified<=constant_value_checks-inline_constants_verified-private_masks_verified-private_unsigned_verified &&
        ordering_verified==ordering_values.size()&&
        ordering_verified<=constant_value_checks-inline_constants_verified-private_masks_verified-private_unsigned_verified-inline_tags_verified&&
        boolean_members_verified==boolean_members.size()&&
        boolean_members_verified<=constant_value_checks-inline_constants_verified-private_masks_verified-
            private_unsigned_verified-inline_tags_verified-ordering_verified&&
        inline_extents_verified==inline_extents.size()&&
        inline_extents_verified<=constant_value_checks-inline_constants_verified-private_masks_verified-
            private_unsigned_verified-inline_tags_verified-ordering_verified-boolean_members_verified&&
        (boolean_members.empty()||(boolean_members.size()==2&&!boolean_members[0].bits&&boolean_members[1].bits==1&&
            inert_value_primary_checks))&&
        (!empty_storage_slots||boolean_members_verified==2)&&
        (ordering_values.empty()||(ordering_values.size()==4&&constant_object_bodies>=17&&
            ordering_values[0].bits==255&&!ordering_values[1].bits&&!ordering_values[2].bits&&
            ordering_values[3].bits==1))&&
        constant_object_bodies<=4096&&constant_object_bodies<=inline_tags_verified+(ordering_verified?17u:0u)&&
        constant_object_bodies==constant_object_absent&&(!constant_object_bodies||
            (!empty_translation_unit&&(ordering_verified||inline_tags_verified)))&&
        tls_physical_regions==tls_declaration_checks && tls_relocation_checks==tls_address_checks &&
        (empty_translation_unit ? empty_machine_proved() :
        (machine_functions && machine_functions<=functions && machine_instructions>=machine_functions &&
        machine_code_bytes>=machine_instructions && machine_mir_instructions && object_bytes>=machine_code_bytes &&
        machine_section_checks && machine_symbol_checks>=machine_functions)) &&
        abi_functions>=machine_functions && abi_functions-machine_functions==machine_pruned_functions &&
        abi_symbol_checks==machine_functions && abi_return_checks>=abi_functions &&
        abi_parameter_checks>=abi_register_arguments && abi_parameter_checks-abi_register_arguments==abi_stack_arguments &&
        abi_stack_argument_bytes%8==0 && abi_stack_argument_bytes/8==abi_stack_arguments &&
        abi_symbol_checks>=abi_mangled_symbols && abi_symbol_checks-abi_mangled_symbols>=abi_c_linkage_symbols; }

    bool accepted() const {
        if(grouped_expected_ownership.observed()||grouped_expected_candidate_attempted)
            return grouped_expected_final_accepted();
        return !provisional_runtime&&checked_body_and_object();
    }
    bool provisional_complete() const {
        return provisional_runtime&&checked_body_and_object()&&provisional_role_declarations==2&&
            provisional_function_index!=UINT32_MAX&&provisional_lowir.covered()&&
            provisional_extent==provisional_lowir.extent&&provisional_machine&&
            provisional_record.lowir_correlation==provisional_allocation.function&&
            provisional_record.extent==provisional_extent;
    }
    bool write_provisional(support::JsonSink& sink,const std::string& source,const std::string& object,
                           const std::string& archive,const sema::NativeAllocationRoleSource& role) const {
        support::JsonWriter out(sink);
        if(!provisional_complete())return false;
        out<<"{\"schema\":\"cxc.native-runtime-obligations.v1\",\"scope\":\"native-selected-runtime-obligations-v1\","
              "\"provisional\":true,\"accepted\":false,\"compileProofComplete\":true,\"source\":";
        support::write_json_string(out,source);out<<",\"object\":";
        support::write_json_string(out,object);out<<",\"objectBytes\":"<<object_bytes<<",\"cxxEdition\":"<<cxx_edition
            <<",\"roleHeader\":";
        support::write_json_string(out,role.path);out<<",\"roleDevice\":"<<role.device<<",\"roleInode\":"<<role.inode
            <<",\"selectedArchive\":";support::write_json_string(out,archive);
        out<<",\"providerMember\":\"alloc.obj\",\"sourceFunctions\":"<<source_functions_checked
            <<",\"initializedFunctions\":"<<initialized_functions<<",\"machineFunctions\":"<<machine_functions
            <<",\"validatedLowIR\":true,\"validatedABI\":true,\"validatedMachine\":true,\"validatedObject\":true,"
              "\"obligations\":[{\"kind\":\"allocation-lifecycle\",\"function\":";
        support::write_json_string(out,provisional_record.function);out<<",\"section\":";
        support::write_json_string(out,provisional_record.section);
        out<<",\"offset\":"<<provisional_record.offset<<",\"size\":"<<provisional_record.size
            <<",\"extent\":"<<provisional_extent<<",\"lowirCorrelation\":"<<provisional_record.lowir_correlation
            <<",\"binding\":"<<unsigned(provisional_record.binding)<<",\"visibility\":"<<unsigned(provisional_record.visibility)
            <<",\"allocationField\":15,\"releaseField\":35,\"privateCells\":"<<provisional_lowir.cells
            <<",\"loads\":"<<provisional_lowir.loads<<",\"stores\":"<<provisional_lowir.stores
            <<",\"uses\":"<<provisional_lowir.uses<<",\"exitPaths\":"<<provisional_lowir.exit_paths
            <<",\"work\":"<<provisional_lowir.work<<"}]}\n";
        return bool(out);
    }

    bool write(support::JsonSink& sink) const {
        support::JsonWriter out(sink);
        out << "{\"kind\":\"policy\",\"schema\":\"cxc.native.safety.v1\",\"mode\":1,"
               "\"backend\":\"native\",\"frontend\":\"CXCfronted\",\"scope\":\"native-runtime-scope-v1\",\"rulesScope\":\"native-language-rules-v1\",\"coreUnionScope\":\"native-core-active-union-v1\",\"coreArrayScope\":\"native-core-fixed-array-v1\",\"coreByteScope\":\"native-core-byte-array-v1\",\"coreTlsScope\":\"native-private-scalar-tls-v1\",\"coreWideScalarScope\":\"native-lp64-unsigned-distance-v1\",\"coreWideNarrowingScope\":\"native-lp64-guarded-u32-v1\",\"coreMutableBoolScope\":\"native-same-tu-mutable-bool-v1\",\"coreArrayViewScope\":\"native-same-tu-readonly-byte-view-v1\",\"coreWideAdditionScope\":\"native-lp64-ptrdiff-guarded-addition-v1\",\"coreSignedDescriptorScope\":\"native-lp64-guarded-descriptor-result-v1\",\"coreInputRangeScope\":\"native-lp64-guarded-input-range-v1\",\"coreEnumScope\":\"native-same-tu-u8-enum-v1\",\"coreTypeOnlyTemplateScope\":\"native-type-identity-patterns-v1\",\"coreInertByteRecordScope\":\"native-inert-byte-record-layout-v1\",\"coreInertOpaqueScope\":\"native-inert-opaque-record-identity-v1\",\"coreStaticScalarMemberScope\":\"native-static-scalar-member-v1\",\"fullStrict\":false,\"cxxEdition\":"
            << cxx_edition << "}\n";
        for (const auto& d : findings) {
            out << "{\"kind\":\"diagnostic\",\"code\":"; support::write_json_string(out,d.code);
            out << ",\"file\":"; support::write_json_string(out,d.file);
            out << ",\"line\":" << d.line << ",\"column\":" << d.column;
            out << ",\"message\":"; support::write_json_string(out,d.message);
            out << ",\"unsupported\":" << (d.unsupported ? "true" : "false") << "}\n";
        }
        for(const auto& d:grouped_expected_discharged) {
            out << "{\"kind\":\"discharged\",\"code\":";support::write_json_string(out,d.code);
            out << ",\"file\":";support::write_json_string(out,d.file);
            out << ",\"line\":" << d.line << ",\"column\":" << d.column << ",\"message\":";
            support::write_json_string(out,d.message);
            out << ",\"unsupported\":" << (d.unsupported?"true":"false") << "}\n";
        }
        out << "{\"kind\":\"summary\",\"functions\":" << functions;
        if(borrowed_table_absent)out
            << ",\"borrowedTableAbsent\":true,\"borrowedLookupAbsent\":true,\"borrowedTableUses\":" << borrowed_table_uses;
        if(unused_terminators)out
            << ",\"unusedNoreturnDeclarations\":" << unused_terminators
            << ",\"unusedNoreturnAbsent\":" << absent_terminators;
        if(dormant_adapter_functions)out
            << ",\"dormantAdapterFunctions\":" << dormant_adapter_functions
            << ",\"dormantAdapterEdges\":" << dormant_adapter_edges
            << ",\"dormantAdapterRoots\":" << dormant_adapter_roots
            << ",\"dormantAdapterAbsent\":" << dormant_adapter_absent;
        if(dormant_string_functions)out
            << ",\"dormantStringFunctions\":" << dormant_string_functions
            << ",\"dormantStringLimits\":" << dormant_string_limits
            << ",\"dormantStringEdges\":" << dormant_string_edges
            << ",\"dormantStringIncoming\":" << dormant_string_incoming
            << ",\"dormantStringRoots\":" << dormant_string_roots
            << ",\"dormantStringAbsent\":" << dormant_string_absent;
        if(dormant_text_fold_functions)out
            << ",\"dormantTextFoldFunctions\":" << dormant_text_fold_functions
            << ",\"dormantTextFoldEdges\":" << dormant_text_fold_edges
            << ",\"dormantTextFoldAbsent\":" << dormant_text_fold_absent;
        if(dormant_scalar_projections)out
            << ",\"dormantScalarProjections\":" << dormant_scalar_projections
            << ",\"dormantScalarAbsent\":" << dormant_scalar_absent;
        if(dormant_float_functions)out
            << ",\"dormantFloatFunctions\":" << dormant_float_functions
            << ",\"dormantFloatEdges\":" << dormant_float_edges
            << ",\"dormantFloatAbsent\":" << dormant_float_absent;
        if(dormant_decimal_methods)out
            << ",\"dormantDecimalMethods\":" << dormant_decimal_methods
            << ",\"dormantDecimalAbsent\":" << absent_decimal_methods;
        if(dormant_view_methods)out
            << ",\"dormantViewMethods\":" << dormant_view_methods
            << ",\"dormantViewAbsent\":" << absent_view_methods
            << ",\"dormantViewFailureCalls\":" << dormant_view_failure_calls;
        if(inline_owner_functions)out
            << ",\"inlineStorageFunctions\":" << inline_owner_functions
            << ",\"inlineStorageAbsent\":" << inline_owner_absent
            << ",\"inlineStorageClasses\":" << inline_owner_classes
            << ",\"inlineStorageInstances\":" << inline_owner_instances
            << ",\"inlineStorageCalls\":" << inline_owner_calls;
        parser_unit.write(out);
        byte_unit.write(out);
        if(integral.source_functions)out
            << ",\"integralSourceFunctions\":" << integral.source_functions
            << ",\"integralSourceInputs\":" << integral.source_inputs
            << ",\"integralSourceOutputs\":" << integral.source_outputs
            << ",\"integralSourceCalls\":" << integral.source_calls
            << ",\"integralSourceAggregates\":" << integral.source_aggregates
            << ",\"integralSourceForwarded\":" << integral.source_forwarded
            << ",\"integralSourceSwitches\":" << integral.source_switches
            << ",\"integralSourceCases\":" << integral.source_cases
            << ",\"integralSourceOperations\":" << integral.source_operations
            << ",\"integralSourceReturns\":" << integral.source_returns
            << ",\"integralSourceAssignments\":" << integral.source_assignments
            << ",\"integralLowIRFunctions\":" << integral.lowir_functions
            << ",\"integralLowIRInputs\":" << integral.lowir_inputs
            << ",\"integralLowIRRecordInputs\":" << integral.lowir_record_inputs
            << ",\"integralLowIROutputs\":" << integral.lowir_outputs
            << ",\"integralLowIRCalls\":" << integral.lowir_calls
            << ",\"integralLowIRArguments\":" << integral.lowir_arguments
            << ",\"integralLowIRAggregateCalls\":" << integral.lowir_aggregate_calls
            << ",\"integralLowIROutputCalls\":" << integral.lowir_output_calls
            << ",\"integralLowIRSwitches\":" << integral.lowir_switches
            << ",\"integralLowIRCases\":" << integral.lowir_cases
            << ",\"integralLowIRCopies\":" << integral.lowir_copies
            << ",\"integralLowIROutputChecks\":" << integral.lowir_output_checks
            << ",\"integralLowIRDivisions\":" << integral.lowir_divisions
            << ",\"integralLowIRLeftShifts\":" << integral.lowir_left_shifts
            << ",\"integralLowIRRightShifts\":" << integral.lowir_right_shifts
            << ",\"integralLowIROperations\":" << integral.lowir_operations
            << ",\"integralLowIRWork\":" << integral.lowir_work
            << ",\"integralLowIRBranches\":" << integral.lowir_branches
            << ",\"integralLowIRReturns\":" << integral.lowir_returns
            << ",\"integralMachineFunctions\":" << integral.machine_functions
            << ",\"integralMachineAggregateEntries\":" << integral.machine_aggregate_entries
            << ",\"integralMachineAggregateCalls\":" << integral.machine_aggregate_calls
            << ",\"integralMachineWordOutputs\":" << integral.machine_word_outputs
            << ",\"integralMachinePairOutputs\":" << integral.machine_pair_outputs
            << ",\"integralMachineOutputCopies\":" << integral.machine_output_copies
            << ",\"integralMachineOutputStores\":" << integral.machine_output_stores
            << ",\"integralMachineDivisions\":" << integral.machine_divisions
            << ",\"integralMachineLeftShifts\":" << integral.machine_left_shifts
            << ",\"integralMachineRightShifts\":" << integral.machine_right_shifts
            << ",\"integralMachineJumpTables\":" << integral.machine_jump_tables
            << ",\"integralMachineTableEntries\":" << integral.machine_table_entries
            << ",\"integralMachineTablePaddingBytes\":" << integral.machine_table_padding_bytes
            << ",\"integralMachineEntries\":" << integral.machine_entries
            << ",\"integralMachineArguments\":" << integral.machine_arguments
            << ",\"integralMachineResults\":" << integral.machine_results
            << ",\"integralMachineReturns\":" << integral.machine_returns
            << ",\"integralMachineCopies\":" << integral.machine_copies
            << ",\"integralPhysicalVerified\":" << (integral.verified?"true":"false");
        if(pair.functions)out
            << ",\"pairRecords\":" << pair.records
            << ",\"pairSourceFunctions\":" << pair.functions
            << ",\"pairSourceInputs\":" << pair.inputs
            << ",\"pairSourceCalls\":" << pair.calls
            << ",\"pairSourceArguments\":" << pair.arguments
            << ",\"pairSourceResults\":" << pair.results
            << ",\"pairSourceResultFunctions\":" << pair.result_functions
            << ",\"pairLowIRFunctions\":" << pair.lowir_functions
            << ",\"pairLowIRInputs\":" << pair.lowir_inputs
            << ",\"pairLowIRCalls\":" << pair.lowir_calls
            << ",\"pairLowIRArguments\":" << pair.lowir_arguments
            << ",\"pairLowIRResults\":" << pair.lowir_results
            << ",\"pairLowIRReturns\":" << pair.lowir_returns
            << ",\"pairLowIRCopies\":" << pair.lowir_copies
            << ",\"pairLowIRPaddedCopies\":" << pair.padded_copies
            << ",\"pairLowIRFieldCopies\":" << pair.field_copies
            << ",\"pairMachineFunctions\":" << pair.retained
            << ",\"pairPrunedFunctions\":" << pair.pruned
            << ",\"pairMachineEntries\":" << pair.machine_entries
            << ",\"pairMachineArguments\":" << pair.machine_arguments
            << ",\"pairMachineCalls\":" << pair.machine_calls
            << ",\"pairMachineResults\":" << pair.machine_results
            << ",\"pairMachineReturns\":" << pair.machine_returns
            << ",\"pairMachineCopies\":" << pair.machine_copies
            << ",\"pairPhysicalVerified\":" << (pair.verified?"true":"false");

        if(!inline_extents.empty()) {
            out << ",\"inlineExtentsVerified\":" << inline_extents_verified << ",\"inlineExtents\":[";
            bool comma=false;
            for(const auto& c:inline_extents) {
                if(comma)out << ',';
                out << "{\"name\":";
                support::write_json_string(out,c.name);
                out << ",\"bits\":" << c.bits << '}';
                comma=true;
            }
            out << ']';
        }
        if(!private_masks.empty()) {
            out << ",\"privateMasksVerified\":" << private_masks_verified << ",\"privateMasks\":[";
            bool comma=false;
            for(const auto& c:private_masks) {
                if(comma)out << ',';
                out << "{\"name\":";
                support::write_json_string(out,c.name);
                out << ",\"bits\":" << c.bits << '}';
                comma=true;
            }
            out << ']';
        }
        if(!private_unsigned.empty()) {
            out << ",\"privateUnsignedVerified\":" << private_unsigned_verified << ",\"privateUnsigned\":[";
            bool comma=false;
            for(const auto& c:private_unsigned) {
                if(comma)out << ',';
                out << "{\"name\":";
                support::write_json_string(out,c.name);
                out << ",\"bits\":" << c.bits << '}';
                comma=true;
            }
            out << ']';
        }
        if(constant_object_bodies)out
            << ",\"constantObjectBodies\":" << constant_object_bodies
            << ",\"constantObjectAbsent\":" << constant_object_absent;
        if(!boolean_members.empty()) {
            out << ",\"booleanMembersVerified\":" << boolean_members_verified << ",\"booleanMembers\":[";
            bool comma=false;
            for(const auto& c:boolean_members) {
                if(comma)out << ',';
                out << "{\"name\":";
                support::write_json_string(out,c.name);
                out << ",\"bits\":" << c.bits << '}';
                comma=true;
            }
            out << ']';
        }
        if(!ordering_values.empty()) {
            out << ",\"orderingBytesVerified\":" << ordering_verified << ",\"orderingBytes\":[";
            bool comma=false;
            for(const auto& c:ordering_values) {
                if(comma)out << ',';
                out << "{\"name\":";
                support::write_json_string(out,c.name);
                out << ",\"bits\":" << c.bits << '}';
                comma=true;
            }
            out << ']';
        }
        if(!inline_tags.empty()) {
            out << ",\"inlineTagsVerified\":" << inline_tags_verified << ",\"inlineTags\":[";
            bool comma=false;
            for(const auto& c:inline_tags) {
                if(comma)out << ',';
                out << "{\"name\":";
                support::write_json_string(out,c.name);
                out << ",\"bits\":" << c.bits << '}';
                comma=true;
            }
            out << ']';
        }
        if(!inline_constants.empty()) {
            out << ",\"inlineConstantsVerified\":" << inline_constants_verified << ",\"inlineConstants\":[";
            bool comma=false;
            for(const auto& c:inline_constants) {
                if(comma)out << ',';
                out << "{\"name\":";
                support::write_json_string(out,c.name);
                out << ",\"bits\":" << c.bits << '}';
                comma=true;
            }
            out << ']';
        }
        out
            << (empty_translation_unit ? ",\"emptyTranslationUnit\":true" : "")
            << (empty_lowir ? ",\"emptyLowIR\":true" : "")
            << (empty_object ? ",\"emptyObject\":true" : "")
            << ",\"sourceFunctionsChecked\":" << source_functions_checked
            << ",\"constantOnlyFunctions\":" << constant_only_functions
            << ",\"unusedInlineEnumFunctions\":" << unused_inline_enum_functions
            << ",\"statements\":" << statements << ",\"expressions\":" << expressions
            << ",\"returns\":" << returns << ",\"referenceBindings\":" << reference_bindings
            << ",\"builtinDeclarationsSkipped\":" << builtin_declarations_skipped
            << ",\"unsafe\":0,\"errors\":" << findings.size()
            << ",\"initializedFunctions\":" << initialized_functions
            << ",\"initializationPartitions\":" << initialization_partitions
            << ",\"closedAliasReads\":" << closed_alias_reads
            << ",\"typeIdentityChecks\":" << type_identity_checks
            << ",\"lookupIdentityChecks\":" << lookup_identity_checks
            << ",\"conversionChecks\":" << conversion_checks
            << ",\"selectedCallChecks\":" << selected_call_checks
            << ",\"templateInstanceChecks\":" << template_instance_checks
            << ",\"templateCallChecks\":" << template_call_checks
            << ",\"templateInstanceReuses\":" << template_instance_reuses
            << ",\"constraintSelectionChecks\":" << constraint_selection_checks
            << ",\"specializationChecks\":" << specialization_checks
            << ",\"normalizedConstraintSelectionChecks\":" << normalized_constraint_selection_checks
            << ",\"constantValueChecks\":" << constant_value_checks
            << ",\"constantCallChecks\":" << constant_call_checks
            << ",\"runtimeFunctionChecks\":" << runtime_function_checks
            << ",\"runtimeCallChecks\":" << runtime_call_checks
            << ",\"noexceptFunctionChecks\":" << noexcept_function_checks
            << ",\"noexceptExpressionChecks\":" << noexcept_expression_checks
            << ",\"wideComparisonChecks\":" << wide_comparisons
            << ",\"wideSubtractionChecks\":" << wide_subtractions
            << ",\"wideLowirComparisons\":" << wide_lowir_comparisons
            << ",\"wideLowirSubtractions\":" << wide_lowir_subtractions
            << ",\"wideNarrowingChecks\":" << wide_narrowings
            << ",\"wideLowirNarrowings\":" << wide_lowir_narrowings
            << ",\"wideNarrowingGuardEdges\":" << wide_narrow_guard_edges
            << ",\"wideAdditionChecks\":" << wide_additions
            << ",\"wideLowirAdditions\":" << wide_lowir_additions
            << ",\"wideAdditionGuardEdges\":" << wide_addition_guard_edges
            << ",\"inertRecordDeclarationChecks\":" << inert_record_declaration_checks
            << ",\"inertRecordFieldChecks\":" << inert_record_field_checks
            << ",\"inertRecordBytes\":" << inert_record_bytes
            << ",\"inertRecordEmbeddedFields\":" << inert_record_embedded_fields
            << ",\"inertRecordEmbeddedBytes\":" << inert_record_embedded_bytes
            << ",\"selectorEdges\":" << selector_edges
            << ",\"selectorCalls\":" << selector_calls
            << ",\"selectorExpressions\":" << selector_expressions
            << ",\"selectorInitializers\":" << selector_initializers
            << ",\"selectorFunctions\":" << selector_functions
            << ",\"selectorNotLowered\":" << selector_not_lowered
            << ",\"inertRecordDemandChecks\":" << inert_record_demand_checks
            << ",\"inertValuePrimaryChecks\":" << inert_value_primary_checks
            << ",\"inertValueAliasTemplateChecks\":" << inert_value_alias_template_checks
            << ",\"inertBooleanValueAliasChecks\":" << inert_boolean_value_alias_checks
            << ",\"inertValueDemandChecks\":" << inert_value_demand_checks
            << ",\"typeOnlyVoidPackAliasChecks\":" << type_only_void_pack_alias_checks
            << ",\"typeOnlyForwardAliasChecks\":" << type_only_forward_alias_checks
            << ",\"numericTraitClasses\":" << numeric_trait_classes
            << ",\"numericTraitValues\":" << numeric_trait_values
            << ",\"numericTraitFunctions\":" << numeric_trait_functions
            << ",\"typeOnlyTemplateChecks\":" << type_only_template_checks
            << ",\"typeOnlyTemplateAliasChecks\":" << type_only_template_alias_checks
            << ",\"typeOnlySelectorEmptyPrimaryChecks\":" << type_only_selector_empty_primary_checks
            << ",\"sameTypePrimaryChecks\":" << same_type_primary_checks
            << ",\"sameTypePartialChecks\":" << same_type_partial_checks
            << ",\"sameTypeConcreteChecks\":" << same_type_concrete_checks
            << ",\"sameTypeValueChecks\":" << same_type_value_checks
            << ",\"cvCompositionPatternChecks\":" << cv_composition_pattern_checks
            << ",\"cvCompositionForwardChecks\":" << cv_composition_forward_checks
            << ",\"cvCompositionConcreteChecks\":" << cv_composition_concrete_checks
            << ",\"cvCompositionResultChecks\":" << cv_composition_result_checks
            << ",\"unaryTypePrimaryChecks\":" << unary_type_primary_checks
            << ",\"unaryTypePartialChecks\":" << unary_type_partial_checks
            << ",\"unaryTypeConcreteChecks\":" << unary_type_concrete_checks
            << ",\"unaryTypeValueChecks\":" << unary_type_value_checks
            << ",\"unaryConstChecks\":" << unary_const_checks
            << ",\"unaryLvalueChecks\":" << unary_lvalue_checks
            << ",\"unaryRvalueChecks\":" << unary_rvalue_checks
            << ",\"unaryPointerChecks\":" << unary_pointer_checks
            << ",\"pointerDelegatePatternChecks\":" << pointer_delegate_pattern_checks
            << ",\"pointerDelegateConcreteChecks\":" << pointer_delegate_concrete_checks
            << ",\"pointerDelegateCvChecks\":" << pointer_delegate_cv_checks
            << ",\"pointerDelegateImplChecks\":" << pointer_delegate_impl_checks
            << ",\"pointerDelegateValueChecks\":" << pointer_delegate_value_checks
            << ",\"removePointerPatternChecks\":" << remove_pointer_pattern_checks
            << ",\"removePointerForwardChecks\":" << remove_pointer_forward_checks
            << ",\"removePointerConcreteChecks\":" << remove_pointer_concrete_checks
            << ",\"removePointerCvChecks\":" << remove_pointer_cv_checks
            << ",\"removePointerPredicateChecks\":" << remove_pointer_predicate_checks
            << ",\"removePointerImplChecks\":" << remove_pointer_impl_checks
            << ",\"removePointerSelectorChecks\":" << remove_pointer_selector_checks
            << ",\"removePointerResultChecks\":" << remove_pointer_result_checks
            << ",\"trivialCopyPatternChecks\":" << trivial_copy_pattern_checks
            << ",\"trivialCopyConcreteChecks\":" << trivial_copy_concrete_checks
            << ",\"trivialCopyFoldChecks\":" << trivial_copy_fold_checks
            << ",\"trivialCopyValueChecks\":" << trivial_copy_value_checks
            << ",\"trivialCopyForwardPatternChecks\":" << trivial_copy_forward_pattern_checks
            << ",\"trivialCopyForwardValueChecks\":" << trivial_copy_forward_value_checks
            << ",\"trivialCopyForwardFoldChecks\":" << trivial_copy_forward_fold_checks
            << ",\"trivialCopyForwardMemberChecks\":" << trivial_copy_forward_member_checks
            << ",\"expectedAlternativePatternChecks\":" << expected_alternative_pattern_checks
            << ",\"expectedAlternativeConcreteChecks\":" << expected_alternative_concrete_checks
            << ",\"expectedAlternativeAssertChecks\":" << expected_alternative_assert_checks
            << ",\"expectedAlternativeValueChecks\":" << expected_alternative_value_checks
            << ",\"expectedAlternativeAssertDemands\":" << expected_alternative_assert_demands
            << ",\"expectedAlternativeValueDemands\":" << expected_alternative_value_demands
            << ",\"expectedAlternativeAssertConsumed\":" << expected_alternative_assert_consumed
            << ",\"expectedAlternativeValueConsumed\":" << expected_alternative_value_consumed
            << ",\"expectedPrimaryConstraintObservations\":" << expected_primary_constraint_observations
            << ",\"expectedPrimaryConstraintValueSites\":" << expected_primary_constraint_value_sites
            << ",\"expectedPrimaryConstraintErrorSites\":" << expected_primary_constraint_error_sites
            << ",\"expectedPrimaryConstraintCompleteSuffixes\":" << expected_primary_constraint_complete_suffixes
            << ",\"expectedPrimaryConstraintNewDemands\":" << expected_primary_constraint_new_demands
            << ",\"expectedPrimaryConstraintNewSelected\":" << expected_primary_constraint_new_selected
            << ",\"expectedPrimaryConstraintNewOther\":" << expected_primary_constraint_new_other
            << ",\"expectedPrimaryConstraintPriorDemands\":" << expected_primary_constraint_prior_demands
            << ",\"expectedPrimaryConstraintPriorStorageReads\":" << expected_primary_constraint_prior_storage_reads
            << ",\"expectedPrimaryConstraintFinalDemands\":" << expected_primary_constraint_final_demands
            << ",\"expectedPrimaryConstraintFinalStorageReads\":" << expected_primary_constraint_final_storage_reads
            << ",\"expectedPrimaryConstraintValueNewSelected\":" << expected_primary_constraint_value_new_selected
            << ",\"expectedPrimaryConstraintErrorNewSelected\":" << expected_primary_constraint_error_new_selected
            << ",\"expectedPrimaryConstraintValueFinalDemands\":" << expected_primary_constraint_value_final_demands
            << ",\"expectedPrimaryConstraintErrorFinalDemands\":" << expected_primary_constraint_error_final_demands
            << ",\"expectedPrimaryConstraintLinkedUnexpectedPrior\":" << expected_primary_constraint_linked_unexpected_prior
            << ",\"expectedPrimaryConstraintLinkedUnexpectedError\":" << expected_primary_constraint_linked_unexpected_error
            << ",\"expectedPrimaryConstraintConsumed\":" << expected_primary_constraint_consumed
            << ",\"expectedPrimaryConstraintRemaining\":" << expected_primary_constraint_remaining
            << ",\"expectedPrimaryConstraintValueConsumed\":" << expected_primary_constraint_value_consumed
            << ",\"expectedPrimaryConstraintErrorConsumed\":" << expected_primary_constraint_error_consumed
            << ",\"expectedReturnSourceRows\":" << expected_return_source_rows
            << ",\"expectedReturnSourceEnrollments\":" << expected_return_source_enrollments
            << ",\"expectedReturnSourceErrors\":" << expected_return_source_errors
            << ",\"expectedReturnSourceValues\":" << expected_return_source_values
            << ",\"expectedCallerSourceRows\":" << expected_caller_source_rows
            << ",\"expectedCallerSourceEnrollments\":" << expected_caller_source_enrollments
            << ",\"expectedCallerSourceReads\":" << expected_caller_source_reads
            << ",\"expectedSourcePending\":" << expected_source_pending
            << ",\"expectedProviderUnexpectedPrimaries\":" << expected_provider_unexpected_primaries
            << ",\"expectedProviderUnexpectedGuides\":" << expected_provider_unexpected_guides
            << ",\"expectedProviderUnexpectedSelections\":" << expected_provider_unexpected_selections
            << ",\"expectedProviderPrimaryDeclarations\":" << expected_provider_primary_declarations
            << ",\"expectedProviderPrimaryConstraints\":" << expected_provider_primary_constraints
            << ",\"expectedProviderVoidForwardObserved\":" << expected_provider_void_forward_observed
            << ",\"expectedProviderVoidForwardDeclarations\":" << expected_provider_void_forward_declarations
            << ",\"expectedProviderDeclarationAliases\":" << expected_provider_declaration_aliases
            << ",\"expectedProviderAliasPrototypes\":" << expected_provider_alias_prototypes
            << ",\"expectedProviderIdentityAssertions\":" << expected_provider_identity_assertions
            << ",\"expectedProviderLayoutObjects\":" << expected_provider_layout_objects
            << ",\"expectedProviderLayoutQueries\":" << expected_provider_layout_queries
            << ",\"expectedProviderSourceFunctions\":" << expected_provider_source_functions
            << ",\"expectedProviderSourceReturns\":" << expected_provider_source_returns
            << ",\"expectedProviderSourceErrors\":" << expected_provider_source_errors
            << ",\"expectedProviderSourceValues\":" << expected_provider_source_values
            << ",\"expectedProviderSelectionSealed\":" << expected_provider_selection_sealed
            << ",\"expectedProviderSelectionStructural\":" << expected_provider_selection_structural
            << ",\"expectedProviderSelectionAttempts\":" << expected_provider_selection_attempts
            << ",\"expectedProviderSelectionCompleted\":" << expected_provider_selection_completed
            << ",\"expectedProviderSelectionRefused\":" << expected_provider_selection_refused
            << ",\"expectedProviderSelectionMirInstructions\":" << expected_provider_selection_mir_instructions
            << ",\"expectedProviderSelectionRetained\":" << expected_provider_selection_retained
            << ",\"expectedProviderSelectionPruned\":" << expected_provider_selection_pruned
            << ",\"expectedProviderSelectionOwnAbiEntries\":" << expected_provider_selection_own_abi_entries
            << ",\"expectedProviderGenericMachineFunctions\":" << expected_provider_generic_machine_functions
            << ",\"expectedProviderGenericMachineInstructions\":" << expected_provider_generic_machine_instructions
            << ",\"expectedProviderGenericMachineBytes\":" << expected_provider_generic_machine_bytes
            << ",\"expectedProviderGenericMachineBranches\":" << expected_provider_generic_machine_branches
            << ",\"expectedProviderGenericMachineRelocations\":" << expected_provider_generic_machine_relocations
            << ",\"expectedProviderGenericMachineSections\":" << expected_provider_generic_machine_sections
            << ",\"expectedProviderGenericMachineSymbols\":" << expected_provider_generic_machine_symbols
            << ",\"expectedProviderExactMachineFunctions\":" << expected_provider_exact_machine_functions
            << ",\"expectedProviderExactMachineInstructions\":" << expected_provider_exact_machine_instructions
            << ",\"expectedProviderExactMachineBytes\":" << expected_provider_exact_machine_bytes
            << ",\"expectedProviderExactMachineStores\":" << expected_provider_exact_machine_stores
            << ",\"expectedProviderExactMachineReturns\":" << expected_provider_exact_machine_returns
            << ",\"expectedProviderPlacedLayoutObjects\":" << expected_provider_placed_layout_objects
            << ",\"expectedProviderPlacedLayoutItems\":" << expected_provider_placed_layout_items
            << ",\"expectedProviderPlacedLayoutBytes\":" << expected_provider_placed_layout_bytes
            << ",\"expectedProviderPlacedLayoutAlignment\":" << expected_provider_placed_layout_alignment
            << ",\"expectedProviderDecodedLayoutObjects\":" << expected_provider_decoded_layout_objects
            << ",\"expectedProviderDecodedLayoutItems\":" << expected_provider_decoded_layout_items
            << ",\"expectedProviderDecodedLayoutBytes\":" << expected_provider_decoded_layout_bytes
            << ",\"expectedProviderDecodedLayoutAlignment\":" << expected_provider_decoded_layout_alignment
            << ",\"expectedProviderDiagnosticElfRoundtrips\":" << expected_provider_diagnostic_elf_roundtrips
            << ",\"expectedProviderDiagnosticElfBytes\":" << expected_provider_diagnostic_elf_bytes
            << ",\"expectedProviderLifetimeClosures\":" << expected_provider_lifetime_closures
            << ",\"expectedProviderLifetimeDestructors\":" << expected_provider_lifetime_destructors
            << ",\"expectedProviderLifetimeReturns\":" << expected_provider_lifetime_returns
            << ",\"expectedProviderLifetimeRegions\":" << expected_provider_lifetime_regions
            << ",\"expectedProviderLifetimeMaterialized\":" << expected_provider_lifetime_materialized
            << ",\"expectedProviderLifetimeCleanupEntries\":" << expected_provider_lifetime_cleanup_entries
            << ",\"expectedProviderPreoptPending\":" << (expected_provider_preopt_pending?"true":"false")
            << ",\"expectedProviderPreoptFunctions\":" << expected_provider_preopt_functions
            << ",\"expectedProviderPreoptDataObjects\":" << expected_provider_preopt_data_objects
            << ",\"expectedProviderPreoptDataItems\":" << expected_provider_preopt_data_items
            << ",\"expectedProviderPreoptDataBytes\":" << expected_provider_preopt_data_bytes
            << ",\"expectedProviderPreoptDataAlignment\":" << expected_provider_preopt_data_alignment
            << ",\"expectedProviderPreoptReturnFunctions\":" << expected_provider_preopt_return_functions
            << ",\"expectedProviderPreoptReturnRegions\":" << expected_provider_preopt_return_regions
            << ",\"expectedProviderPreoptReturnInstructions\":" << expected_provider_preopt_return_instructions
            << ",\"expectedProviderPreoptReturnUses\":" << expected_provider_preopt_return_uses
            << ",\"expectedProviderPreoptReturnCfgBlocks\":" << expected_provider_preopt_return_cfg_blocks
            << ",\"expectedProviderPreoptReturnErrors\":" << expected_provider_preopt_return_errors
            << ",\"expectedProviderPreoptReturnValues\":" << expected_provider_preopt_return_values
            << ",\"unexpectedConstraintObservations\":" << unexpected_constraint_observations
            << ",\"unexpectedConstraintCompleteSuffixes\":" << unexpected_constraint_complete_suffixes
            << ",\"unexpectedConstraintNewDemands\":" << unexpected_constraint_new_demands
            << ",\"unexpectedConstraintNewSelected\":" << unexpected_constraint_new_selected
            << ",\"unexpectedConstraintNewOther\":" << unexpected_constraint_new_other
            << ",\"unexpectedConstraintPriorDemands\":" << unexpected_constraint_prior_demands
            << ",\"unexpectedConstraintPriorStorageReads\":" << unexpected_constraint_prior_storage_reads
            << ",\"unexpectedConstraintFinalDemands\":" << unexpected_constraint_final_demands
            << ",\"unexpectedConstraintFinalStorageReads\":" << unexpected_constraint_final_storage_reads
            << ",\"unexpectedConstraintConsumed\":" << unexpected_constraint_consumed
            << ",\"unexpectedConstraintRemaining\":" << unexpected_constraint_remaining
            << ",\"unexpectedSourceLayouts\":" << unexpected_source_layouts
            << ",\"unexpectedSourceConstructors\":" << unexpected_source_constructors
            << ",\"unexpectedSourceGetters\":" << unexpected_source_getters
            << ",\"unexpectedSourceInitialized\":" << unexpected_source_initialized
            << ",\"unexpectedSourceGuides\":" << unexpected_source_guides
            << ",\"unexpectedSourceDestinations\":" << unexpected_source_destinations
            << ",\"unexpectedSourceReads\":" << unexpected_source_reads
            << ",\"unexpectedSourceEnrollments\":" << unexpected_source_enrollments
            << ",\"unexpectedSourceGuideDeclarations\":" << unexpected_source_guide_declarations
            << ",\"unexpectedSourceGuideSelections\":" << unexpected_source_guide_selections
            << ",\"unexpectedSourceDemands\":" << unexpected_source_demands
            << ",\"unexpectedSourceRulePrimaries\":" << unexpected_source_rule_primaries
            << ",\"unexpectedSourceRuleGuides\":" << unexpected_source_rule_guides
            << ",\"unexpectedSourceRuleAliases\":" << unexpected_source_rule_aliases
            << ",\"unexpectedSourceRuleOwners\":" << unexpected_source_rule_owners
            << ",\"unexpectedSourceRuleReads\":" << unexpected_source_rule_reads
            << ",\"unexpectedLowirPending\":" << (unexpected_lowir_pending?"true":"false")
            << ",\"unexpectedLowirPlans\":" << unexpected_lowir_plans
            << ",\"unexpectedLowirRegions\":" << unexpected_lowir_regions
            << ",\"unexpectedLowirLoads\":" << unexpected_lowir_loads
            << ",\"unexpectedLowirStores\":" << unexpected_lowir_stores
            << ",\"unexpectedLowirGetterReads\":" << unexpected_lowir_getter_reads
            << ",\"unexpectedLowirCompares\":" << unexpected_lowir_compares
            << ",\"unexpectedMachineVerified\":" << (unexpected_machine_verified?"true":"false")
            << ",\"unexpectedMachineFunctions\":" << unexpected_machine_functions
            << ",\"unexpectedMachineRegions\":" << unexpected_machine_regions
            << ",\"unexpectedMachineLoads\":" << unexpected_machine_loads
            << ",\"unexpectedMachineStores\":" << unexpected_machine_stores
            << ",\"unexpectedMachineCompares\":" << unexpected_machine_compares
            << ",\"unexpectedMachineBranches\":" << unexpected_machine_branches
            << ",\"unexpectedMachineReturns\":" << unexpected_machine_returns_checked
            << ",\"unexpectedMachineBytes\":" << unexpected_machine_bytes
            << ",\"unexpectedMachineInstructions\":" << unexpected_machine_instructions
            << ",\"referenceOrPatternChecks\":" << reference_or_pattern_checks
            << ",\"referenceOrConcreteChecks\":" << reference_or_concrete_checks
            << ",\"referenceOrOperandChecks\":" << reference_or_operand_checks
            << ",\"referenceOrValueChecks\":" << reference_or_value_checks
            << ",\"typeOnlyTemplatePartialChecks\":" << type_only_template_partial_checks
            << ",\"typeOnlyTemplateDemandChecks\":" << type_only_template_demand_checks
            << ",\"groupedExpectedProviderDeclarationWitnesses\":" << grouped_expected_provider_declaration_witnesses
            << ",\"groupedExpectedCallerDeclarationWitnesses\":" << grouped_expected_caller_declaration_witnesses
            << ",\"groupedExpectedEnumDeclarations\":" << grouped_expected_enum_declarations
            << ",\"groupedExpectedEnumEnumerators\":" << grouped_expected_enum_enumerators
            << ",\"groupedExpectedRecordDeclarations\":" << grouped_expected_record_declarations
            << ",\"groupedExpectedRecordFields\":" << grouped_expected_record_fields
            << ",\"groupedExpectedRecordBytes\":" << grouped_expected_record_bytes
            << ",\"groupedIndependentRecordDeclarations\":" << grouped_independent_record_declarations
            << ",\"groupedIndependentRecordFields\":" << grouped_independent_record_fields
            << ",\"groupedIndependentRecordBytes\":" << grouped_independent_record_bytes
            << ",\"groupedInertTemplateDeclarations\":" << grouped_inert_template_declarations
            << ",\"groupedInertAliasDeclarations\":" << grouped_inert_alias_declarations
            << ",\"groupedExpectedProviderStorageDeclarations\":" << grouped_expected_provider_storage_declarations
            << ",\"groupedExpectedProviderStorageMembers\":" << grouped_expected_provider_storage_members
            << ",\"groupedExpectedProviderUnexpectedPrimaries\":" << grouped_expected_provider_unexpected_primaries
            << ",\"groupedExpectedProviderUnexpectedGuides\":" << grouped_expected_provider_unexpected_guides
            << ",\"groupedExpectedProviderUnexpectedSelections\":" << grouped_expected_provider_unexpected_selections
            << ",\"groupedExpectedProviderPrimaryDeclarations\":" << grouped_expected_provider_primary_declarations
            << ",\"groupedExpectedProviderPrimaryConstraints\":" << grouped_expected_provider_primary_constraints
            << ",\"groupedExpectedProviderVoidForwardObserved\":" << grouped_expected_provider_void_forward_observed
            << ",\"groupedExpectedProviderVoidForwardDeclarations\":" << grouped_expected_provider_void_forward_declarations
            << ",\"groupedExpectedProviderDeclarationAliases\":" << grouped_expected_provider_declaration_aliases
            << ",\"groupedExpectedProviderAliasPrototypes\":" << grouped_expected_provider_alias_prototypes
            << ",\"groupedExpectedProviderIdentityAssertions\":" << grouped_expected_provider_identity_assertions
            << ",\"groupedExpectedProviderLayoutObjects\":" << grouped_expected_provider_layout_objects
            << ",\"groupedExpectedProviderLayoutQueries\":" << grouped_expected_provider_layout_queries
            << ",\"groupedExpectedProviderSourceStatus\":";
        support::write_json_string(out,grouped_expected_provider_source_status);
        out << ",\"groupedExpectedProviderSourceFailure\":";
        if(grouped_expected_provider_source_failure.empty())out << "null";
        else support::write_json_string(out,grouped_expected_provider_source_failure);
        out << ",\"groupedExpectedProviderSourceDemandObserved\":" << (grouped_expected_provider_source_demand_observed?"true":"false")
            << ",\"groupedExpectedProviderSourceDefinitions\":" << grouped_expected_provider_source_definitions
            << ",\"groupedExpectedProviderSourceRoles\":" << grouped_expected_provider_source_roles
            << ",\"groupedExpectedProviderSourceExternalProviders\":" << grouped_expected_provider_source_external_providers
            << ",\"groupedExpectedProviderSourceRootDemands\":" << grouped_expected_provider_source_root_demands
            << ",\"groupedExpectedProviderSourceMemberDemands\":" << grouped_expected_provider_source_member_demands
            << ",\"groupedExpectedProviderSourceDistinctDemands\":" << grouped_expected_provider_source_distinct_demands
            << ",\"groupedExpectedProviderSourceLists\":" << grouped_expected_provider_source_lists
            << ",\"groupedExpectedProviderSourceGuardTrapEdges\":" << grouped_expected_provider_source_guard_trap_edges
            << ",\"groupedExpectedProviderSourcePendingRows\":" << grouped_expected_provider_source_pending_rows
            << ",\"groupedExpectedDiagnosticCollectionProviderPending\":" << (grouped_expected_diagnostic_collection_provider_pending?"true":"false")
            << ",\"groupedExpectedDiagnosticCollectionCallerAttempted\":" << (grouped_expected_diagnostic_collection_caller_attempted?"true":"false")
            << ",\"groupedExpectedDiagnosticCollectionCallerSourceChecked\":" << (grouped_expected_diagnostic_collection_caller_source_checked?"true":"false")
            << ",\"groupedExpectedDiagnosticCollectionLoweredUnits\":" << grouped_expected_diagnostic_collection_lowered_units
            << ",\"groupedExpectedProviderSourceFunctions\":" << grouped_expected_provider_source_functions
            << ",\"groupedExpectedProviderSourceReturns\":" << grouped_expected_provider_source_returns
            << ",\"groupedExpectedProviderSourceErrors\":" << grouped_expected_provider_source_errors
            << ",\"groupedExpectedProviderSourceValues\":" << grouped_expected_provider_source_values
            << ",\"groupedExpectedCallerStorageDeclarations\":" << grouped_expected_caller_storage_declarations
            << ",\"groupedExpectedCallerStorageMembers\":" << grouped_expected_caller_storage_members
            << ",\"groupedExpectedCallerUnexpectedPrimaries\":" << grouped_expected_caller_unexpected_primaries
            << ",\"groupedExpectedCallerUnexpectedGuides\":" << grouped_expected_caller_unexpected_guides
            << ",\"groupedExpectedCallerUnexpectedSelections\":" << grouped_expected_caller_unexpected_selections
            << ",\"groupedExpectedCallerPrimaryDeclarations\":" << grouped_expected_caller_primary_declarations
            << ",\"groupedExpectedCallerPrimaryConstraints\":" << grouped_expected_caller_primary_constraints
            << ",\"groupedExpectedCallerVoidForwardObserved\":" << grouped_expected_caller_void_forward_observed
            << ",\"groupedExpectedCallerVoidForwardDeclarations\":" << grouped_expected_caller_void_forward_declarations
            << ",\"groupedExpectedCallerDeclarationAliases\":" << grouped_expected_caller_declaration_aliases
            << ",\"groupedExpectedCallerAliasPrototypes\":" << grouped_expected_caller_alias_prototypes
            << ",\"groupedExpectedCallerSourceStatus\":";
        support::write_json_string(out,grouped_expected_caller_source_status);
        out << ",\"groupedExpectedCallerSourceFailure\":";
        if(grouped_expected_caller_source_failure.empty())out << "null";
        else support::write_json_string(out,grouped_expected_caller_source_failure);
        out << ",\"groupedExpectedCallerSourceDemandObserved\":" << (grouped_expected_caller_source_demand_observed?"true":"false")
            << ",\"groupedExpectedCallerSourceDefinitions\":" << grouped_expected_caller_source_definitions
            << ",\"groupedExpectedCallerSourceRoles\":" << grouped_expected_caller_source_roles
            << ",\"groupedExpectedCallerSourceExternalProviders\":" << grouped_expected_caller_source_external_providers
            << ",\"groupedExpectedCallerSourceRootDemands\":" << grouped_expected_caller_source_root_demands
            << ",\"groupedExpectedCallerSourceMemberDemands\":" << grouped_expected_caller_source_member_demands
            << ",\"groupedExpectedCallerSourceDistinctDemands\":" << grouped_expected_caller_source_distinct_demands
            << ",\"groupedExpectedCallerSourceLists\":" << grouped_expected_caller_source_lists
            << ",\"groupedExpectedCallerSourceGuardTrapEdges\":" << grouped_expected_caller_source_guard_trap_edges
            << ",\"groupedExpectedCallerSourceFunctions\":" << grouped_expected_caller_source_functions
            << ",\"groupedExpectedCallerSourceOwners\":" << grouped_expected_caller_source_owners
            << ",\"groupedExpectedCallerSourceGuards\":" << grouped_expected_caller_source_guards
            << ",\"groupedExpectedCallerSourceReads\":" << grouped_expected_caller_source_reads
            << ",\"groupedExpectedCallerSourceReturns\":" << grouped_expected_caller_source_returns
            << ",\"groupedExpectedCallerSourcePendingRows\":" << grouped_expected_caller_source_pending_rows
            << ",\"groupedExpectedCandidateAttempted\":" << (grouped_expected_candidate_attempted?"true":"false")
            << ",\"groupedExpectedCandidateProviderCaptured\":" << (grouped_expected_candidate_provider_captured?"true":"false")
            << ",\"groupedExpectedCandidateCallerCaptured\":" << (grouped_expected_candidate_caller_captured?"true":"false")
            << ",\"groupedExpectedCandidateBridgeObserved\":" << (grouped_expected_candidate_bridge_observed?"true":"false")
            << ",\"groupedExpectedCandidatePreoptObserved\":" << (grouped_expected_candidate_preopt_observed?"true":"false")
            << ",\"groupedExpectedCandidateFailure\":";
        if(grouped_expected_candidate_failure.empty())out << "null";
        else support::write_json_string(out,grouped_expected_candidate_failure);
        out << ",\"groupedExpectedCandidateProviderDefinitions\":" << grouped_expected_candidate_provider_definitions
            << ",\"groupedExpectedCandidateCallerDefinitions\":" << grouped_expected_candidate_caller_definitions
            << ",\"groupedExpectedCandidateOwners\":" << grouped_expected_candidate_owners
            << ",\"groupedExpectedCandidateReads\":" << grouped_expected_candidate_reads
            << ",\"groupedExpectedCandidateCalls\":" << grouped_expected_candidate_calls
            << ",\"groupedExpectedCandidateMachineAttempted\":" << (grouped_expected_candidate_machine_attempted?"true":"false")
            << ",\"groupedExpectedCandidateMachineCompleted\":" << (grouped_expected_candidate_machine_completed?"true":"false")
            << ",\"groupedExpectedCandidateMachineFailure\":";
        if(grouped_expected_candidate_machine_failure.empty())out << "null";
        else support::write_json_string(out,grouped_expected_candidate_machine_failure);
        out
            << ",\"groupedExpectedCandidateMachineAbiFunctions\":" << grouped_expected_candidate_machine_abi_functions
            << ",\"groupedExpectedCandidateMachineAbiCalls\":" << grouped_expected_candidate_machine_abi_calls
            << ",\"groupedExpectedCandidateMachineAbiParameters\":" << grouped_expected_candidate_machine_abi_parameters
            << ",\"groupedExpectedCandidateMachineAbiReturns\":" << grouped_expected_candidate_machine_abi_returns
            << ",\"groupedExpectedCandidateMachineRegisterArguments\":" << grouped_expected_candidate_machine_register_arguments
            << ",\"groupedExpectedCandidateMachineStackArguments\":" << grouped_expected_candidate_machine_stack_arguments
            << ",\"groupedExpectedCandidateMachineStackArgumentBytes\":" << grouped_expected_candidate_machine_stack_argument_bytes
            << ",\"groupedExpectedCandidateMachineProviderOwnEntries\":" << grouped_expected_candidate_machine_provider_own_entries
            << ",\"groupedExpectedCandidateMachineMirInstructions\":" << grouped_expected_candidate_machine_mir_instructions
            << ",\"groupedExpectedCandidateMachineRetained\":" << grouped_expected_candidate_machine_retained
            << ",\"groupedExpectedCandidateMachinePruned\":" << grouped_expected_candidate_machine_pruned
            << ",\"groupedExpectedCandidatePhysicalAttempted\":" << (grouped_expected_candidate_physical_attempted?"true":"false")
            << ",\"groupedExpectedCandidatePhysicalObserved\":" << (grouped_expected_candidate_physical_observed?"true":"false")
            << ",\"groupedExpectedCandidatePhysicalExactImageRetained\":" << (grouped_expected_candidate_physical_exact_image_retained?"true":"false")
            << ",\"groupedExpectedCandidatePhysicalFailure\":";
        if(grouped_expected_candidate_physical_failure.empty())out << "null";
        else support::write_json_string(out,grouped_expected_candidate_physical_failure);
        out
            << ",\"groupedExpectedCandidatePhysicalGenericFunctions\":" << grouped_expected_candidate_physical_generic_functions
            << ",\"groupedExpectedCandidatePhysicalGenericInstructions\":" << grouped_expected_candidate_physical_generic_instructions
            << ",\"groupedExpectedCandidatePhysicalGenericBytes\":" << grouped_expected_candidate_physical_generic_bytes
            << ",\"groupedExpectedCandidatePhysicalControlHypotheses\":" << grouped_expected_candidate_physical_control_hypotheses
            << ",\"groupedExpectedCandidatePhysicalProviderFunctions\":" << grouped_expected_candidate_physical_provider_functions
            << ",\"groupedExpectedCandidatePhysicalProviderEchoes\":" << grouped_expected_candidate_physical_provider_echoes
            << ",\"groupedExpectedCandidatePhysicalPlacedItems\":" << grouped_expected_candidate_physical_placed_items
            << ",\"groupedExpectedCandidatePhysicalDecodedItems\":" << grouped_expected_candidate_physical_decoded_items
            << ",\"groupedExpectedCandidatePhysicalElfBytes\":" << grouped_expected_candidate_physical_elf_bytes
            << ",\"groupedExpectedCandidatePhysicalEntryDefinitions\":" << grouped_expected_candidate_physical_entry_definitions
            << ",\"groupedExpectedCandidatePhysicalTargetDefinitions\":" << grouped_expected_candidate_physical_target_definitions
            << ",\"groupedExpectedCandidatePhysicalTargetCalls\":" << grouped_expected_candidate_physical_target_calls
            << ",\"groupedExpectedFinalAdmission\":" << (grouped_expected_final_accepted()?"true":"false")
            << ",\"groupedExpectedFinalAdmissionScope\":";
        if(grouped_expected_final_accepted())support::write_json_string(out,NativeProgramGroupedOwnership::scope);
        else out << "null";
        out << ",\"groupedExpectedDischargedSourceRows\":" << grouped_expected_discharged.size()
            << ",\"groupedExpectedDischargedPendingRows\":" << (grouped_expected_final_accepted()?grouped_expected_discharged.size()+3:0)
            << ",\"groupedExpectedDischargedStageClasses\":"
            << (grouped_expected_final_accepted()?"[\"preopt\",\"machine\",\"physical\"]":"[]")
        
            << ",\"enumDeclarationChecks\":" << enum_declaration_checks
            << ",\"enumEnumeratorChecks\":" << enum_enumerator_checks
            << ",\"enumParameterChecks\":" << enum_parameter_checks
            << ",\"enumAbiParameterChecks\":" << enum_abi_parameter_checks
            << ",\"enumArgumentChecks\":" << enum_argument_checks
            << ",\"enumComparisonChecks\":" << enum_comparison_checks
            << ",\"enumLowirComparisons\":" << enum_lowir_comparisons
            << ",\"wideRangeAdditionChecks\":" << wide_range_additions
            << ",\"wideRangeLowirAdditions\":" << wide_range_lowir_additions
            << ",\"wideRangeGuardEdges\":" << wide_range_guard_edges
            << ",\"wideSignedComparisonChecks\":" << wide_signed_comparisons
            << ",\"wideSignedLowirComparisons\":" << wide_signed_lowir_comparisons
            << ",\"wideSignedNarrowingChecks\":" << wide_signed_narrowings
            << ",\"wideSignedLowirNarrowings\":" << wide_signed_lowir_narrowings
            << ",\"wideSignedGuardEdges\":" << wide_signed_guard_edges
            << ",\"wideSignedLiteralNegationChecks\":" << wide_signed_literal_negations
            << ",\"wideSignedLowirLiteralNegations\":" << wide_signed_lowir_literal_negations
            << ",\"mutableBoolParameterChecks\":" << mutable_bool_parameter_checks
            << ",\"mutableBoolArgumentChecks\":" << mutable_bool_argument_checks
            << ",\"mutableBoolReadChecks\":" << mutable_bool_read_checks
            << ",\"mutableBoolWriteChecks\":" << mutable_bool_write_checks
            << ",\"mutableBoolLowirCalls\":" << mutable_bool_lowir_calls
            << ",\"mutableBoolLowirReads\":" << mutable_bool_lowir_reads
            << ",\"mutableBoolLowirWrites\":" << mutable_bool_lowir_writes
            << ",\"arrayViewParameterChecks\":" << array_view_parameter_checks
            << ",\"arrayViewArgumentChecks\":" << array_view_argument_checks
            << ",\"arrayViewReadChecks\":" << array_view_read_checks
            << ",\"arrayViewLowirCalls\":" << array_view_lowir_calls
            << ",\"arrayViewLowirReads\":" << array_view_lowir_reads
            << ",\"arrayViewOwnerCells\":" << array_view_owner_cells
            << ",\"integerRuleFunctions\":" << integer_rule_functions
            << ",\"integerRuleChecks\":" << integer_rule_checks
            << ",\"integerRuleProved\":" << integer_rule_proved
            << ",\"integerRuleWorkSteps\":" << integer_rule_work_steps
            << ",\"integerRuleStateCells\":" << integer_rule_state_cells
            << ",\"sharedLoanChecks\":" << shared_loan_checks
            << ",\"exclusiveLoanChecks\":" << exclusive_loan_checks
            << ",\"lexicalLoanEnds\":" << lexical_loan_ends
            << ",\"mutableAliasWrites\":" << mutable_alias_writes
            << ",\"enumBitwiseDeclarationChecks\":" << enum_bitwise_declaration_checks
            << ",\"byteBridgeDeclarationChecks\":" << byte_bridge_declaration_checks
            << ",\"dormantPredicates\":" << dormant_predicates
            << ",\"dormantPredicatesNotLowered\":" << dormant_predicates_not_lowered
            << ",\"dormantEnumUnions\":" << dormant_enum_unions
            << ",\"dormantEnumPoints\":" << dormant_enum_points
            << ",\"dormantEnumRanges\":" << dormant_enum_ranges
            << ",\"dormantGuardedReads\":" << dormant_guarded_reads
            << ",\"dormantSearchFunctions\":" << dormant_search_functions
            << ",\"dormantSearchEdges\":" << dormant_search_edges
            << ",\"dormantSearchNotLowered\":" << dormant_search_not_lowered
            << ",\"dormantThrowHelpers\":" << dormant_throw_helpers
            << ",\"dormantThrowConstructors\":" << dormant_throw_constructors
            << ",\"dormantThrowAbsent\":" << dormant_throw_absent
            << ",\"dormantCountFunctions\":" << dormant_count_functions
            << ",\"dormantCountEdges\":" << dormant_count_edges
            << ",\"dormantCountLinks\":" << dormant_count_links
            << ",\"dormantCountAtomics\":" << dormant_count_atomics
            << ",\"dormantCountCallbacks\":" << dormant_count_callbacks
            << ",\"dormantCountNotLowered\":" << dormant_count_not_lowered
            << ",\"dormantCountLimitAbsent\":" << dormant_count_limit_absent
            << ",\"dormantSharedFunctions\":" << dormant_shared_functions
            << ",\"dormantSharedFormations\":" << dormant_shared_forms
            << ",\"dormantSharedRequests\":" << dormant_shared_requests
            << ",\"dormantSharedAliasRequests\":" << dormant_shared_alias_requests
            << ",\"dormantSharedNotLowered\":" << dormant_shared_not_lowered
            << ",\"dormantUniqueFunctions\":" << dormant_unique_functions
            << ",\"dormantUniqueFormations\":" << dormant_unique_formations
            << ",\"dormantUniqueKeys\":" << dormant_unique_keys
            << ",\"dormantUniqueNotLowered\":" << dormant_unique_not_lowered
            << ",\"dormantExceptionFunctions\":" << dormant_exception_functions
            << ",\"dormantExceptionEdges\":" << dormant_exception_edges
            << ",\"dormantExceptionNotLowered\":" << dormant_exception_not_lowered
            << ",\"dormantTextRelays\":" << dormant_text_relays
            << ",\"dormantTextRelaysAbsent\":" << dormant_text_relays_absent
            << ",\"dormantTextBridges\":" << dormant_text_bridges
            << ",\"dormantTextBridgesAbsent\":" << dormant_text_bridges_absent
            << ",\"dormantTextFunctions\":" << dormant_text_functions
            << ",\"dormantTextTables\":" << dormant_text_tables
            << ",\"dormantTextCalls\":" << dormant_text_calls
            << ",\"dormantTextLiterals\":" << dormant_text_literals
            << ",\"dormantTextNotLowered\":" << dormant_text_not_lowered
            << ",\"dormantTextTablesNotLowered\":" << dormant_text_tables_not_lowered
            << ",\"dormantTextCalleesNotLowered\":" << dormant_text_callees_not_lowered
            << ",\"byteServiceClassChecks\":" << byte_service_class_checks
            << ",\"byteServiceDeclarationChecks\":" << byte_service_declaration_checks
            << ",\"staticMemberClassChecks\":" << static_member_class_checks
            << ",\"staticMemberDeclarationChecks\":" << static_member_declaration_checks
            << ",\"staticMemberBodyChecks\":" << static_member_body_checks
            << ",\"staticMemberRuntimeCalls\":" << static_member_runtime_calls
            << ",\"staticMemberDemandChecks\":" << static_member_demand_checks
            << ",\"staticMemberAbiChecks\":" << static_member_abi_checks
            << ",\"staticMemberConstantOnlyChecks\":" << static_member_constant_only_checks
            << ",\"staticMemberLowirCalls\":" << static_member_lowir_calls
            << ",\"staticMemberLowirWork\":" << static_member_lowir_work
            << ",\"sdkInertOpaqueAliasChecks\":" << sdk_inert_opaque_alias_checks
            << ",\"sdkInertOpaqueForwardChecks\":" << sdk_inert_opaque_forward_checks
            << ",\"sdkInertOpaqueDemandChecks\":" << sdk_inert_opaque_demand_checks
            << ",\"sdkInertTypeAliasChecks\":" << sdk_inert_type_alias_checks
            << ",\"sdkHeaderInputs\":" << sdk_header_inputs
            << ",\"editionFeatureChecks\":" << edition_feature_checks
            << ",\"loopProofChecks\":" << loop_proof_checks
            << ",\"controlTransferChecks\":" << control_transfer_checks
            << ",\"mixedUnionPatternChecks\":" << mixed_union_pattern_checks
            << ",\"mixedUnionConcreteChecks\":" << mixed_union_concrete_checks
            << ",\"mixedUnionLifetimeChecks\":" << mixed_union_lifetime_checks
            << ",\"mixedUnionReads\":" << mixed_union_reads
            << ",\"mixedUnionValueLifetimes\":" << mixed_union_value_lifetimes
            << ",\"mixedUnionErrorLifetimes\":" << mixed_union_error_lifetimes
            << ",\"mixedUnionValueRegions\":" << mixed_union_value_regions
            << ",\"mixedUnionErrorEnumRegions\":" << mixed_union_error_enum_regions
            << ",\"mixedUnionErrorU64Regions\":" << mixed_union_error_u64_regions
            << ",\"mixedUnionNestedProjections\":" << mixed_union_nested_projections
            << ",\"wideRecordLayoutChecks\":" << wide_record_layout_checks
            << ",\"wideRecordLifetimeChecks\":" << wide_record_lifetime_checks
            << ",\"wideRecordEnumFields\":" << wide_record_enum_fields
            << ",\"wideRecordU64Fields\":" << wide_record_u64_fields
            << ",\"wideRecordReads\":" << wide_record_reads
            << ",\"wideRecordWrites\":" << wide_record_writes
            << ",\"wideRecordEnumRegions\":" << wide_record_enum_regions
            << ",\"wideRecordU64Regions\":" << wide_record_u64_regions
            << ",\"objectLayoutChecks\":" << object_layout_checks
            << ",\"objectLifetimeChecks\":" << object_lifetime_checks
            << ",\"memberAccessChecks\":" << member_access_checks
            << ",\"objectCallChecks\":" << object_call_checks
            << ",\"unionLayoutChecks\":" << union_layout_checks
            << ",\"unionLifetimeChecks\":" << union_lifetime_checks
            << ",\"unionReadChecks\":" << union_read_checks
            << ",\"unionWriteChecks\":" << union_write_checks
            << ",\"unionMergeChecks\":" << union_merge_checks
            << ",\"unionPhysicalRegions\":" << union_physical_regions
            << ",\"arrayAliasChecks\":" << array_alias_checks
            << ",\"arrayLayoutChecks\":" << array_layout_checks
            << ",\"arrayLifetimeChecks\":" << array_lifetime_checks
            << ",\"arrayBoundsChecks\":" << array_bounds_checks
            << ",\"arrayReadChecks\":" << array_read_checks
            << ",\"arrayWriteChecks\":" << array_write_checks
            << ",\"arrayPhysicalRegions\":" << array_physical_regions
            << ",\"byteReadChecks\":" << byte_read_checks
            << ",\"byteWriteChecks\":" << byte_write_checks
            << ",\"bytePhysicalRegions\":" << byte_physical_regions
            << ",\"tlsDeclarationChecks\":" << tls_declaration_checks
            << ",\"tlsReadChecks\":" << tls_read_checks << ",\"tlsWriteChecks\":" << tls_write_checks
            << ",\"tlsLowirReads\":" << tls_lowir_reads << ",\"tlsLowirWrites\":" << tls_lowir_writes
            << ",\"tlsAddressChecks\":" << tls_address_checks << ",\"tlsPhysicalRegions\":" << tls_physical_regions
            << ",\"tlsRelocationChecks\":" << tls_relocation_checks
            << ",\"emptyStorageLifetimes\":" << empty_storage_lifetimes
            << ",\"emptyStorageSlots\":" << empty_storage_slots
            << ",\"emptyStorageClears\":" << empty_storage_clears
            << ",\"objectMemoryRegions\":" << object_memory_regions
            << ",\"objectFieldReads\":" << object_field_reads
            << ",\"objectFieldWrites\":" << object_field_writes
            << ",\"cfgNodes\":" << cfg_nodes
            << ",\"cfgEdges\":" << cfg_edges
            << ",\"cfgWorkSteps\":" << cfg_work_steps
            << ",\"cfgEdgeWorkSteps\":" << cfg_edge_work_steps
            << ",\"cfgRounds\":" << cfg_rounds
            << ",\"cfgScheduleNodeSteps\":" << cfg_schedule_node_steps
            << ",\"cfgScheduleEdgeSteps\":" << cfg_schedule_edge_steps
            << ",\"cfgBlocks\":" << cfg_blocks
            << ",\"cfgInstructions\":" << cfg_instructions
            << ",\"validatedLowIR\":" << (validated_lowir ? "true" : "false")
            << ",\"machineFunctions\":" << machine_functions
            << ",\"machineInstructions\":" << machine_instructions
            << ",\"machineCodeBytes\":" << machine_code_bytes
            << ",\"machineBranchChecks\":" << machine_branch_checks
            << ",\"machineRelocationChecks\":" << machine_relocation_checks
            << ",\"machineSectionChecks\":" << machine_section_checks
            << ",\"machineSymbolChecks\":" << machine_symbol_checks
            << ",\"machineMirInstructions\":" << machine_mir_instructions
            << ",\"machinePrunedFunctions\":" << machine_pruned_functions
            << ",\"objectBytes\":" << object_bytes
            << ",\"validatedMachine\":" << (validated_machine ? "true" : "false")
            << ",\"validatedObject\":" << (validated_object ? "true" : "false")
            << ",\"abiFunctions\":" << abi_functions
            << ",\"abiCalls\":" << abi_calls
            << ",\"abiParameterChecks\":" << abi_parameter_checks
            << ",\"abiReturnChecks\":" << abi_return_checks
            << ",\"abiRegisterArguments\":" << abi_register_arguments
            << ",\"abiStackArguments\":" << abi_stack_arguments
            << ",\"abiStackArgumentBytes\":" << abi_stack_argument_bytes
            << ",\"abiSymbolChecks\":" << abi_symbol_checks
            << ",\"abiMangledSymbols\":" << abi_mangled_symbols
            << ",\"abiCLinkageSymbols\":" << abi_c_linkage_symbols
            << ",\"validatedABI\":" << (validated_abi ? "true" : "false")
            << ",\"accepted\":" << (accepted() ? "true" : "false") << "}\n";
        return !!out;
    }
    bool publish(const std::string& path) const {
        if (path.empty()) return true;
        NativeOutputTransaction file(path);
        return file.open() && write(file.output()) && file.commit();
    }
};
}

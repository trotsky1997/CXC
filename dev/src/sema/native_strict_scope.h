// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include "sema/native_strict_parser_source.h"
#include "sema/native_strict_allocation_source.h"
#include "sema/native_expected_projection_plan.h"
namespace syntax { struct TranslationUnit; struct Expr; struct ClassSpecifier; struct DeductionGuideDecl; }
namespace sema {
struct SemanticGraph;
struct Entity;
struct ClassEntity;
struct Type;
struct FunctionEntity;
struct VariableEntity;
struct DataMember;
struct NativeStrictSummarySet;
class Analyzer;
struct NativeStrictScopeFinding
{
    std::string code;
    std::string message;
    // SourceFiles starts at physical offset zero; UINT32_MAX is absent.
    uint32_t location = UINT32_MAX;
    bool unsupported = false;
};
struct NativeStrictTlsIdentity {const VariableEntity* variable;uint32_t initial_bits;bool unsigned_value;std::size_t reads=0,writes=0;};
enum class NativeStrictEmptyInit : uint8_t { None, Default, Value };
struct NativeStrictObjectIdentity {
    const FunctionEntity* function;
    const VariableEntity* variable;
    bool wide_record=false;
    const DataMember* mixed_union_active=nullptr;
    NativeStrictEmptyInit empty_init=NativeStrictEmptyInit::None;
};
struct NativeStrictMutableReferenceIdentity {const FunctionEntity* function;const VariableEntity* reference;const VariableEntity* owner;};
struct NativeStrictMutableBoolParameter {const FunctionEntity* function;uint32_t parameter;};
struct NativeStrictMutableBoolCall {const FunctionEntity* caller;const FunctionEntity* callee;const VariableEntity* owner;};
struct NativeStrictEnumParameter {
    const FunctionEntity* function;
    const Entity* parameter;
    const syntax::Expr* undemanded_test=nullptr;
};
struct NativeStrictArrayViewParameter {const FunctionEntity* function;uint32_t parameter;};
struct NativeStrictArrayViewCall {const FunctionEntity* caller;const FunctionEntity* callee;const VariableEntity* owner;};
struct NativeStrictArrayViewRead {const FunctionEntity* function;uint32_t offset;};
struct NativeStrictIntegerCandidate {const FunctionEntity* function;const syntax::Expr* expression;};
struct NativeStrictCallEdge {const FunctionEntity* caller; const FunctionEntity* callee; uint32_t location;};

// Complete, same-graph definitions. Source and LowIR keep separate
// identities; the driver joins them before the semantic unit expires.
struct NativeStrictBytePlan {
    const ClassEntity* record=nullptr;
    std::vector<const DataMember*> fields;
    std::vector<const Type*> enumerations;
    std::vector<const FunctionEntity*> functions;
    struct Call {const FunctionEntity* caller;const FunctionEntity* callee;const syntax::Expr* expression;};
    struct Aggregate {const FunctionEntity* function;const syntax::Expr* expression;const ClassEntity* record;};
    struct Local {const FunctionEntity* function;const VariableEntity* variable;const syntax::Expr* initializer;};
    std::vector<Local> locals;
    struct Literal {const FunctionEntity* function;const syntax::Expr* expression;std::string bytes;};
    std::vector<Call> calls;
    std::vector<Aggregate> aggregates;
    std::vector<Literal> literals; // decoded payloads, excluding the terminating NUL
    std::size_t inputs=0,outputs=0,switches=0,cases=0,returns=0,field_reads=0,selector_functions=0;
};
struct NativeStrictIntegralPlan {
    const ClassEntity* record=nullptr;
    const Type* enumeration=nullptr;
    std::vector<const FunctionEntity*> functions;
    struct Call {const FunctionEntity* caller;const FunctionEntity* callee;const syntax::Expr* expression;};
    std::vector<Call> calls;
    std::vector<NativeStrictIntegerCandidate> operations,aggregates;
    std::size_t inputs=0,outputs=0,forwarded=0,switches=0,cases=0,returns=0,assignments=0;
};
// Actual same-unit source identities: no general semantic or ABI recipe.
struct NativeStrictUnexpectedPlan {
    const FunctionEntity* function=nullptr;
    const VariableEntity* source=nullptr;
    const VariableEntity* destination=nullptr;
    const FunctionEntity* constructor=nullptr;
    const FunctionEntity* copy=nullptr;
    const FunctionEntity* getter=nullptr;
    const DataMember* parent=nullptr;
    const DataMember* fields[2]={};
    const syntax::Expr* source_initializer=nullptr;
    const syntax::Expr* initializer=nullptr;
    const syntax::Expr* argument=nullptr;
    const syntax::Expr* getter_calls[2]={};
    const syntax::Expr* leaves[2]={};
    const syntax::Expr* comparisons[2]={};
    uint32_t return_bits[3]={};
    const syntax::ClassSpecifier* primary_pattern=nullptr;
    const syntax::DeductionGuideDecl* guide_written=nullptr;
    const FunctionEntity* guide_declaration=nullptr;
    const FunctionEntity* guide_selected=nullptr;
    bool operator==(const NativeStrictUnexpectedPlan&)const=default;
};
// Actual per-unit source identity and six checked typed query values.
// This is a pending observation, never a cross-unit or runtime certificate.
struct NativeStrictExpectedProviderSource {
    NativeExpectedProviderPlan plan{};
    const VariableEntity* layout=nullptr;
    std::array<uint64_t,6> values{};
    uint32_t location=UINT32_MAX;
    bool operator==(const NativeStrictExpectedProviderSource&)const=default;
};
struct NativeStrictScopeResult
{
    NativeParserSource parser{};
    NativeParserForwardSource parser_forward{};
    NativeParserInterface parser_interface{};
    NativeStrictExpectedProviderSource expected_provider_source{};
    bool expected_provider_lowir_pending=false;
    bool empty_translation_unit=false;
    std::vector<NativeStrictScopeFinding> findings;
    std::vector<NativeStrictUnexpectedPlan> unexpected_local_plans;
    bool unexpected_lowir_pending=false;
    NativeAllocationSourceIdentity provisional_allocation;
    std::size_t provisional_allocation_role_declarations=0;
    // Actual typed body entities checked, consumed while SemanticGraph lives.
    std::vector<const FunctionEntity*> checked_functions;
    // Subset of checked_functions with checked by-value pair signatures and
    // bodies. One selected direct edge per source call, while the graph lives.
    std::vector<const FunctionEntity*> checked_pair_functions;
    std::vector<NativeStrictCallEdge> pair_calls;
    NativeStrictIntegralPlan integral;
    NativeStrictBytePlan bytes;
    std::vector<const FunctionEntity*> checked_static_members;
    // An exact, closed family of checked but non-executable definitions.
    const VariableEntity* borrowed_table=nullptr;
    const FunctionEntity* borrowed_lookup=nullptr;
    std::size_t borrowed_table_uses=0;
    std::vector<const FunctionEntity*> unused_terminators;
    std::vector<const FunctionEntity*> dormant_view_methods;
    std::vector<const FunctionEntity*> dormant_decimal_methods;
    std::size_t dormant_view_failure_calls=0;
    std::vector<const FunctionEntity*> inline_owner_functions;
    std::size_t inline_owner_classes=0,inline_owner_instances=0,inline_owner_calls=0;
    std::vector<const FunctionEntity*> dormant_predicates;
    std::size_t dormant_enum_unions=0,dormant_enum_points=0,dormant_enum_ranges=0,dormant_guarded_reads=0;
    std::vector<const FunctionEntity*> dormant_searches;
    std::size_t dormant_search_edges=0;
    // Only complete if the lowering owner independently verifies absence.
    std::vector<const FunctionEntity*> dormant_exception_functions;
    std::vector<const FunctionEntity*> dormant_text_fold;
    std::vector<const FunctionEntity*> dormant_scalar_projections;
    std::vector<const FunctionEntity*> dormant_adapter_functions;
    std::size_t dormant_adapter_edges=0,dormant_adapter_roots=0;
    std::vector<const FunctionEntity*> dormant_string_functions;
    std::vector<const VariableEntity*> dormant_string_limits;
    std::size_t dormant_string_edges=0,dormant_string_incoming=0,dormant_string_roots=0;
    std::vector<const FunctionEntity*> dormant_float_functions;
    std::size_t dormant_float_edges=0;
    std::size_t dormant_exception_edges=0;
    // The declaration proof is provisional until the lowering owner
    // independently confirms no issued symbol or function entry.
    std::vector<const FunctionEntity*> dormant_shared_functions;
    std::size_t dormant_shared_forms=0,dormant_shared_requests=0,dormant_shared_alias_requests=0;
    std::vector<const FunctionEntity*> dormant_unique_functions;
    std::size_t dormant_unique_formations=0,dormant_unique_keys=0;
    const FunctionEntity *dormant_throw_helper=nullptr,*dormant_throw_constructor=nullptr;
    std::vector<const FunctionEntity*> dormant_count_functions;
    const VariableEntity* dormant_count_limit=nullptr;
    std::size_t dormant_count_edges=0,dormant_count_links=0,dormant_count_atomics=0,dormant_count_callbacks=0;
    std::vector<const FunctionEntity*> dormant_text_functions,dormant_text_callees,dormant_text_bridges,dormant_text_relays;
    std::vector<const VariableEntity*> dormant_text_tables;
    std::size_t dormant_text_calls=0,dormant_text_literals=0;
    std::vector<NativeStrictCallEdge> static_member_calls;
    std::vector<NativeStrictObjectIdentity> checked_objects;
    std::size_t mixed_union_pattern_checks=0,mixed_union_concrete_checks=0,mixed_union_lifetime_checks=0,mixed_union_reads=0;
    std::size_t mixed_union_value_lifetimes=0,mixed_union_error_lifetimes=0;
    std::vector<NativeStrictTlsIdentity> checked_tls;
    std::vector<const VariableEntity*> value_only_constants;
    // Empty tag identities have no value-read permission and no payload.
    std::vector<const VariableEntity*> inline_tags;
    struct OrderingValue { const VariableEntity* variable; uint64_t bits; };
    std::vector<OrderingValue> ordering_values;
    std::vector<const VariableEntity*> boolean_members;
    std::vector<const FunctionEntity*> constant_object_bodies;
    std::vector<const VariableEntity*> unmaterialized_constants;
    std::vector<NativeStrictCallEdge> runtime_edges;
    std::vector<NativeStrictMutableReferenceIdentity> mutable_references;
    std::vector<const FunctionEntity*> arithmetic_functions;
    std::vector<NativeStrictIntegerCandidate> integer_candidates;
    std::vector<NativeStrictMutableBoolParameter> mutable_bool_parameters;
    std::vector<NativeStrictMutableBoolCall> mutable_bool_calls;
    // Distinct closed view source identities; no generic pointer admission.
    std::size_t selector_edges=0,selector_calls=0,selector_expressions=0,selector_initializers=0;
    std::vector<const FunctionEntity*> dormant_selectors;
    std::vector<NativeStrictEnumParameter> enum_parameters;
    std::vector<NativeStrictArrayViewParameter> array_view_parameters;
    std::vector<NativeStrictArrayViewCall> array_view_calls;
    std::vector<NativeStrictArrayViewRead> array_view_reads;
    std::size_t array_view_parameter_checks=0,array_view_argument_checks=0,array_view_read_checks=0;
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
    std::size_t unexpected_constraint_observations=0,unexpected_constraint_complete_suffixes=0,unexpected_constraint_new_demands=0,unexpected_constraint_new_selected=0,unexpected_constraint_new_other=0;
    std::size_t unexpected_constraint_prior_demands=0,unexpected_constraint_prior_storage_reads=0,unexpected_constraint_final_demands=0,unexpected_constraint_final_storage_reads=0;
    std::size_t unexpected_constraint_consumed=0,unexpected_constraint_remaining=0;
    std::size_t unexpected_source_layouts=0,unexpected_source_constructors=0,unexpected_source_getters=0,unexpected_source_initialized=0;
    std::size_t unexpected_source_guides=0,unexpected_source_destinations=0,unexpected_source_reads=0,unexpected_source_enrollments=0;
    std::size_t unexpected_source_guide_declarations=0,unexpected_source_guide_selections=0,unexpected_source_demands=0;
    std::size_t unexpected_source_rule_primaries=0,unexpected_source_rule_guides=0,unexpected_source_rule_aliases=0,unexpected_source_rule_owners=0,unexpected_source_rule_reads=0;
    std::size_t reference_or_pattern_checks=0,reference_or_concrete_checks=0,reference_or_operand_checks=0,reference_or_value_checks=0;
    std::size_t type_only_forward_alias_checks=0;
    std::size_t type_only_void_pack_alias_checks=0;
    std::size_t inert_value_primary_checks=0,inert_value_alias_template_checks=0,inert_boolean_value_alias_checks=0,inert_value_demand_checks=0;
    std::size_t enum_declaration_checks=0,enum_enumerator_checks=0,enum_parameter_checks=0,enum_argument_checks=0,enum_comparison_checks=0;
    std::size_t functions = 0, statements = 0, expressions = 0, returns = 0, reference_bindings = 0;
    std::size_t builtin_declarations_skipped = 0;
    std::size_t type_identity_checks = 0, lookup_identity_checks = 0;
    std::size_t conversion_checks = 0, selected_call_checks = 0;
    std::size_t template_instance_checks = 0, template_call_checks = 0, template_instance_reuses = 0;
    std::size_t constraint_selection_checks = 0, specialization_checks = 0;
    std::size_t normalized_constraint_selection_checks = 0;
    std::size_t constant_value_checks = 0, constant_call_checks = 0;
    std::size_t edition_feature_checks = 0;
    std::size_t loop_proof_checks = 0, control_transfer_checks = 0;
    std::size_t object_layout_checks = 0, object_lifetime_checks = 0, member_access_checks = 0, object_call_checks = 0;
    std::size_t wide_record_layout_checks=0,wide_record_lifetime_checks=0,wide_record_enum_fields=0,wide_record_u64_fields=0,wide_record_reads=0,wide_record_writes=0;
    std::size_t union_layout_checks=0,union_lifetime_checks=0,union_read_checks=0,union_write_checks=0,union_merge_checks=0;
    std::size_t byte_read_checks=0,byte_write_checks=0;
    std::size_t wide_comparisons=0,wide_subtractions=0,wide_narrowings=0,wide_additions=0,wide_range_additions=0;
    std::size_t wide_signed_comparisons=0,wide_signed_narrowings=0,wide_signed_literal_negations=0;
    std::size_t mutable_bool_parameter_checks=0,mutable_bool_argument_checks=0,mutable_bool_read_checks=0,mutable_bool_write_checks=0;
    std::size_t array_alias_checks=0,array_layout_checks=0,array_lifetime_checks=0,array_bounds_checks=0,array_read_checks=0,array_write_checks=0;
    std::size_t runtime_function_checks = 0, runtime_call_checks = 0, noexcept_function_checks = 0, noexcept_expression_checks = 0;
    std::size_t sdk_inert_type_alias_checks = 0;
    std::size_t sdk_inert_opaque_alias_checks=0,sdk_inert_opaque_forward_checks=0,sdk_inert_opaque_demand_checks=0;
    std::size_t enum_bitwise_declaration_checks=0;
    std::size_t byte_bridge_declaration_checks=0,byte_service_class_checks=0,byte_service_declaration_checks=0;
    std::size_t static_member_class_checks=0,static_member_declaration_checks=0,static_member_body_checks=0,static_member_runtime_calls=0,static_member_demand_checks=0;
    std::size_t borrow_summary_functions=0, borrow_parameter_checks=0, borrow_argument_checks=0;
    std::size_t borrow_forward_checks=0, borrow_read_checks=0;
    std::size_t external_summary_checks=0, external_summary_reuses=0;
    std::size_t shared_loan_checks=0, exclusive_loan_checks=0, lexical_loan_ends=0;
};
// Closed typed local lexical and scalar scope admission, after native semantics. This is one
// explicitly bounded policy, not all Strict semantics. Unknown constructs
// and unproved reference origins produce unsupported findings. LowIR initialization
// coverage is a separate required obligation; this pass does not infer it.
// builtin_begin/end is the source manager's physical compiler-owned range,
// not a presumed path or #line spelling. Zero denotes no generated prelude.
// Cheap structural candidate check before any ordinary source enrollment work.
bool MayObserveUnexpectedLocalSource(const syntax::TranslationUnit&,const SemanticGraph&);
NativeStrictScopeResult CheckNativeStrictScope(const syntax::TranslationUnit&,
                                               uint32_t builtin_begin, uint32_t builtin_end, const SemanticGraph& graph, unsigned edition, Analyzer& analyzer,
                                               const NativeStrictSummarySet* summaries=nullptr,
                                               const NativeAllocationRoleSource* allocation_role=nullptr,
                                               // Only the driver joining this exact plan through machine proof.
                                               bool byte_pipeline=false,bool parser_forward=false);
NativeStrictScopeResult CheckNativeStrictUnexpectedSourceRules(const syntax::TranslationUnit&,
    uint32_t builtin_begin,uint32_t builtin_end,const SemanticGraph&,unsigned edition,Analyzer&,
    const NativeStrictUnexpectedPlan& exact,bool observe_lowir=false);
NativeStrictScopeResult CheckNativeStrictExpectedProviderSourceRules(const syntax::TranslationUnit&,
    uint32_t builtin_begin,uint32_t builtin_end,const SemanticGraph&,unsigned edition,Analyzer&,
    const NativeStrictExpectedProviderSource& exact);
}

#pragma once
#include "gpu_compile/native_program_facts.hpp"
#include "lowir_cfg.hpp"
#include "lowir_use_def.hpp"
#include "lowir_fold.hpp"
#include "lowir_type_columns.hpp"
#include "reachability.hpp"
#include "dominators.hpp"
#include "lowir_init_facts.hpp"
#include "lowir_liveness.hpp"
#include "lowir_pointer_origins.hpp"
#include "lowir_pointer_derefs.hpp"
#include "lowir_constprop.hpp"
#include "lowir_loops.hpp"
#include "lowir_critical_edges.hpp"
#include "lowir_postdominators.hpp"
#include "lowir_control_dependence.hpp"
#include "lowir_reaching_defs.hpp"
#include "lowir_register_intervals.hpp"
#include "lowir_pointer_nullness.hpp"
#include "lowir_local_facts.hpp"
#include "lowir_local_store_liveness.hpp"
#include "lowir_phi_parallel_copy.hpp"
#include "lowir_pointer_alignment.hpp"
#include "lowir_stack_epochs.hpp"
#include "lowir_branch_facts.hpp"
#include "lowir_effect_summary.hpp"
#include "lowir_block_schedule.hpp"
#include "lowir_local_alias_pairs.hpp"
#include "lowir_atomic_order_facts.hpp"
#include "lowir_eh_regions.hpp"
#include "native_strict_exception_flow.hpp"
#include "lowir_cleanup_exit_paths.hpp"
#include "lowir_induction_facts.hpp"
#include "lowir_affine_loop_bounds.hpp"
#include "lowir_loop_invariant.hpp"
#include "lowir_value_interval.hpp"
#include "lowir_known_bits.hpp"
#include "lowir_unsigned_branch_ranges.hpp"
#include "lowir_slot_overlap.hpp"
#include "lowir_memory_copy_facts.hpp"
#include "lowir_dead_values.hpp"
#include "lowir_call_graph.hpp"
#include "lowir_return_origins.hpp"
#include "lowir_call_argument_origins.hpp"
#include "lowir_signed_branch_ranges.hpp"
#include "lowir_null_branch_refinement.hpp"
#include "lowir_release_acquire_candidates.hpp"
#include "lowir_mixed_atomic_accesses.hpp"
#include "lowir_memory_transfer_overlap.hpp"
#include "lowir_phi_edge_range_join.hpp"
#include "lowir_phi_constants.hpp"
#include "lowir_call_effect_coverage.hpp"
#include "lowir_direct_call_constants.hpp"
#include "lowir_direct_return_alias.hpp"
#include "lowir_stack_address_store.hpp"
#include "lowir_branch_index_bounds.hpp"
#include "lowir_copy_lifetime_effect.hpp"
#include "lowir_unwind_call_summary.hpp"
#include "lowir_interprocedural_effects.hpp"
#include "lowir_slot_init_partitions.hpp"
#include "lowir_stack_lifetime_cfg.hpp"
#include "lowir_feasible_cfg.hpp"
#include "lowir_memory_initialization_copy.hpp"
#include "lowir_live_borrow_uses.hpp"
#include "lowir_signed_range.hpp"
#include "lowir_bounded_index_observations.hpp"
#include "lowir_integer_faults.hpp"
#include "leaf_register_assignment.hpp"
#include "support/dump_output_fwd.h"
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

enum class FactState { computed, empty, unsupported, error };
struct FactStage {
    FactState state = FactState::unsupported;
    Device requested = Device::cpu, used = Device::cpu;
    bool attempted = false, completed = false, fallback = false;
    std::string message;
};
struct UnreachableSource {
    lowir::BlockId block = lowir::kNoId;
    lowir::InstId instruction = lowir::kNoId;
    lowir::DebugLocation location{};
    std::string source_file;
};
struct LowirInstructionSource { lowir::InstId instruction=lowir::kNoId; lowir::DebugLocation location{}; std::string source_file; };
struct LowirFunctionFacts {
    lowir::SymbolId symbol = lowir::kNoId;
    lowir::SignatureId signature = lowir::kNoId;
    std::string name, object_name, source_file;
    lowir::DebugLocation location{};
    FactStage cfg_stage, use_def_stage, fold_stage, dominance_stage, init_stage, liveness_stage, pointer_origin_stage, constprop_stage, loop_stage, phi_stage, postdominance_stage, control_dependence_stage, reaching_definition_stage, interval_stage;
    LowirCfg cfg;
    ReachabilityResult reachability;
    std::vector<UnreachableSource> unreachable_source;
    DominatorResult dominance;
    LowirLoopForest loops;
    CriticalEdgeResult phi_edges;
    LowirPostDominatorResult postdominance;
    LowirControlDependence control_dependence;
    LowirReachingDefinitions reaching_definitions;
    LowirRegisterIntervals intervals;
    FactStage nullness_stage;
    LowirPointerNullness nullness;
    LowirPointerAlignment pointer_alignment;
    std::vector<LowirStackEpochAccess> stack_epochs;
    LowirBranchFactsResult branch_facts;
    LowirEffectSummary effect_summary;
    LowirScheduleResult schedule;
    LowirLocalAliasPairs alias_pairs;
    std::vector<LowirAtomicOrderFact> atomics;
    LowirEhRegions eh_regions;
    NativeExceptionFlowSummary exception_flow;
    CleanupExitPaths cleanup_exits;
    std::vector<LowirInductionFact> induction;
    std::vector<LowirAffineLoopBound> affine_loop_bounds;
    LowirLoopInvariantResult loop_invariants;
    LowirValueIntervals value_intervals;
    LowirKnownBitsResult known_bits;
    std::vector<LowirBranchRangeObservation> unsigned_branch_ranges;
    LowirAdjacentSlotOverlaps slot_overlaps;
    std::vector<LowirReturnPointerObservation> return_origins;
    std::vector<LowirSignedBranchRangeObservation> signed_branch_ranges;
    std::vector<LowirNullBranchEdge> null_branch_edges;
    LowirReleaseAcquireCandidates release_acquire;
    LowirMixedAtomicAccesses mixed_atomic;
    std::vector<LowirMemoryTransferOverlap> transfer_overlaps;
    std::vector<LowirStackAddressStore> stack_address_stores;
    std::vector<LowirBranchIndexBounds> branch_index_bounds;
    std::vector<LowirPhiEdgeRangeProjection> phi_edge_ranges;
    PhiConstantResult phi_constants;
    std::vector<LowirCopyLifetimeEffect> copy_lifetime_effects;
    std::vector<LowirMemoryCopyFact> memory_copies;
    std::vector<LowirUnusedPureValue> unused_values;
    LocalInstructionFacts local;
    LocalStoreLiveness local_store_liveness;
    std::vector<LowirMemoryAccessRange> memory_ranges;
    std::vector<LowirInstructionSource> instruction_sources;
    PhiParallelCopyResult phi_copies;
    LowirLiveness liveness;
    LowirPointerOrigins pointer_origins;
    ConstPropResult constprop;
    std::vector<LowirIntegerFault> integer_faults;
    bool integer_faults_computed=false;
    std::vector<LowirPointerDereference> pointer_dereferences;
    LowirInitFacts init_input;
    LowirSlotInitPartitions init_partitions;
    std::vector<StrictFactsResult> partition_results;
    FactStage stack_lifetime_stage, feasible_cfg_stage, live_borrow_stage;
    LowirStackLifetimeResult stack_lifetime;
    LowirFeasibleCfgResult feasible_cfg;
    std::vector<LowirMemoryInitializationCopy> memory_initialization;
    LowirLiveBorrowUses live_borrows;
    LowirSignedRanges signed_ranges;
    std::vector<LowirIndexRange> index_ranges;
    FactStage index_range_stage;
    LeafRegisterPlan leaf_register_plan;
    StrictFactsResult init;
    std::vector<LowirInitDiagnostic> init_diagnostics;
    LowirUseDef use_def_input;
    UseDefIndex use_def;
    LowirFoldPlan fold_input;
    LowirFoldResult fold;
    std::vector<lowir::InstId> skipped_folds;
    LowIrTypeColumns types;
    std::string type_error;
};
struct LowirFacts {
    target_model::Target target = target_model::Target::Linux;
    Device requested = Device::cpu;
    bool ok = true, complete = true;
    std::vector<LowirFunctionFacts> functions;
    LowirCallGraph call_graph;
    LowirCallArgumentOrigins call_argument_origins;
    LowirDirectCallConstants direct_call_constants;
    std::vector<LowirDirectReturnAlias> direct_return_aliases;
    LowirUnwindCallSummary unwind_calls;
    LowirInterproceduralEffects interprocedural_effects;
    LowirCallEffectCoverage call_effect_coverage;
};

// A read-only analysis of each current function definition. Source ids survive
// every dense stage mapping. This never rewrites IR or invokes an optimizer.
LowirFacts analyze_lowir_facts(const lowir::Program& program, Device requested,
                              std::uint32_t maximum_rounds = 4096);
bool write_lowir_facts_json(cxc::support::DumpOutput& output, const LowirFacts& facts,
                            const std::string& input_name = {});
// Distinct ordinary multi-source observation; never a Strict proof.
struct NativeProgramCallerAbiSeal;
struct NativeProgramSelectedAbiObservation;
struct NativeProgramPhysicalAbiObservation;
bool write_native_program_facts_json(cxc::support::DumpOutput& output,
    const lowir::Program& program,const LowirFacts& facts,const NativeProgramSites& sites,
    NativeProgramCallerAbiSeal* selected=nullptr);
// Finish only a requested staged Program report, after actual selection.
bool finish_native_program_abi_json(cxc::support::DumpOutput& output,
    const NativeProgramCallerAbiSeal&,const NativeProgramSelectedAbiObservation&,
    const NativeProgramPhysicalAbiObservation&);
// Complete bounded owned report; refusal preserves the prior output.
bool write_lowir_facts_json(std::string& output, std::size_t maximum_bytes,
                            const LowirFacts& facts, const std::string& input_name = {});

} }

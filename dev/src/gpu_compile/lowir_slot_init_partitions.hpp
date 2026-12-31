#pragma once

#include "lowir_init_facts.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>

namespace cxc { namespace gpu_compile {

// Each partition uses the full 64-bit StrictNode fact mask. Bound the total
// number of graphs so callers can estimate the maximum analysis work.
constexpr std::size_t lowir_slot_init_bits_per_partition = 64;
constexpr std::size_t lowir_slot_init_max_partitions = 16;

// Closed typed scalar field regions of a specific physical local object slot.
struct LowirObjectFieldRegion {
    lowir::SlotId slot;
    uint64_t byte_offset;
    lowir::Type type;
    std::string name;
    bool array_element=false; // exact source-checked contiguous scalar array cell
    bool mixed_nested=false; // exact checked active two-field mixed record, depth two only
};

struct LowirSlotInitPartitions {
    std::vector<LowirInitFacts> partitions;
    std::string unsupported;
    std::uint32_t unsupported_inst = UINT32_MAX;
    std::size_t closed_alias_reads = 0;
    std::size_t object_regions = 0, object_field_reads = 0, object_field_writes = 0, mixed_nested_projections=0;
    std::size_t mutable_alias_writes=0;
    std::unordered_map<uint32_t,std::pair<std::size_t,std::size_t>> tls_uses;
    std::size_t tls_addresses=0;
    std::vector<std::pair<uint32_t,lowir::SlotId>> mutable_bool_calls;
    std::size_t mutable_bool_reads=0,mutable_bool_writes=0;
    std::vector<std::pair<uint32_t,lowir::SlotId>> array_view_calls;
    std::vector<uint32_t> array_view_read_offsets;
    std::size_t array_view_owner_cells=0;

    bool supported() const { return unsupported.empty(); }
};

// Partition by ascending original SlotId. Each graph has the same node order,
// instruction mapping, locations and control flow. Only its fact mapping and
// transfer masks differ. An unsupported body produces no usable partitions.
LowirSlotInitPartitions lower_slot_init_partitions(const lowir::FunctionBody& body);

// Same CFG projection, extended only after the caller has proved source
// immutable-reference scope. Independently closes every pointer definition
// and use in the actual LowIR: fixed direct scalar-slot address, one binding
// store to each pointer slot, pointer-slot load, and full-width read-only
// access to the same owner. No indirect writes, calls with pointers, escaped
// addresses or pointer arithmetic. Pointer and referent initialization both
// remain independent CFG facts. Does not rewrite the input program.
LowirSlotInitPartitions lower_closed_scalar_slot_init_partitions(const lowir::FunctionBody& body);
// Fields must be sorted by (slot, byte_offset), complete for each object;
// physically close exact direct field addresses and full-width accesses.
LowirSlotInitPartitions lower_closed_object_slot_init_partitions(
    const lowir::FunctionBody& body, const std::vector<LowirObjectFieldRegion>& regions);

// A checked, fieldless local with automatic duration. This is storage
// identity only: never an integer field or a readable initialization fact.
struct LowirEmptyStorage {
    lowir::SlotId slot=lowir::kNoId;
    bool value_initialized=false;
};
LowirSlotInitPartitions lower_closed_empty_slot_init_partitions(
    const lowir::FunctionBody&,LowirEmptyStorage);

// A closed source-program proof supplies the exact typed readonly
// referent of each actual symbol's parameter position. Void means scalar
// by value. No input artifact supplies these contracts.
using LowirMutableAliases = std::unordered_map<lowir::SlotId,lowir::SlotId>;
using LowirBorrowContracts = std::unordered_map<uint32_t,std::vector<lowir::Type>>;
using LowirMutableBoolSymbols = std::unordered_set<uint32_t>;
using LowirArrayViewSymbols = std::unordered_set<uint32_t>;
LowirSlotInitPartitions lower_closed_borrow_slot_init_partitions(
    const lowir::FunctionBody&,const std::vector<LowirObjectFieldRegion>&,
    uint32_t symbol,const LowirBorrowContracts&,const LowirMutableAliases& mutable_aliases={},
    const LowirMutableBoolSymbols* mutable_bool=nullptr,const LowirArrayViewSymbols* array_view=nullptr);
using LowirTlsRegions = std::unordered_map<uint32_t,lowir::Type>;
LowirSlotInitPartitions lower_closed_lexical_slot_init_partitions(
    const lowir::FunctionBody&,const std::vector<LowirObjectFieldRegion>&,const LowirMutableAliases&,const LowirTlsRegions* tls=nullptr);

// The caller retains each successful result in partition order. This also
// permits dispatch through analyze_init_facts with the caller's device and
// round budget, preserving the existing Outcome error and fallback handling.
// Results must be complete and correspond to the supplied graphs. Diagnostics
// are returned in instruction order, then original SlotId order.
std::vector<LowirInitDiagnostic> slot_init_partition_diagnostics(
    const LowirSlotInitPartitions& graphs,
    const std::vector<StrictFactsResult>& results);

// Integration in lowir_facts: lower once per FunctionBody. On unsupported(),
// report unsupported and unsupported_inst without dispatching. Otherwise call
// analyze_init_facts(graphs.partitions[i], requested, maximum_rounds) for each
// partition. Propagate any failed Outcome through the existing stage error path;
// retain the successful StrictFactsResult values in partition order. Pass them
// to slot_init_partition_diagnostics and publish the returned diagnostics.
// Resolve slot_name and source_file using the same Program name table and
// location handling as the existing single-graph initialization stage. Mark
// the stage computed only after every partition completes successfully.

} } // namespace cxc::gpu_compile

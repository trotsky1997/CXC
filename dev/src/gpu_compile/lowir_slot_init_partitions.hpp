#pragma once

#include "lowir_init_facts.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// Each partition uses the full 64-bit StrictNode fact mask. Bound the total
// number of graphs so callers can estimate the maximum analysis work.
constexpr std::size_t lowir_slot_init_bits_per_partition = 64;
constexpr std::size_t lowir_slot_init_max_partitions = 16;

struct LowirSlotInitPartitions {
    std::vector<LowirInitFacts> partitions;
    std::string unsupported;
    std::uint32_t unsupported_inst = UINT32_MAX;
    std::size_t closed_alias_reads = 0;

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

// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "lowir_slot_init_partitions.hpp"

namespace cxc::gpu_compile {

// The frontend establishes these in memory for a closed same-TU set of
// ordinary, trivial, non-overlapping records. Never infer a type from its
// ABI classes, user-visible spelling, file, or object size alone.
enum class NativePairLayout : uint8_t { unknown, u64_u64, u64_bool };
struct NativePairRecord {
    NativePairLayout layout=NativePairLayout::unknown;
    uint32_t bytes=0,alignment=0;
    uint32_t first_field=UINT32_MAX,second_field=UINT32_MAX;
    uint32_t first_offset=UINT32_MAX,second_offset=UINT32_MAX;
};
struct NativePairCall {
    lowir::InstId instruction=lowir::kNoId;
    lowir::SymbolId target=lowir::kNoId;
    uint32_t source_target=UINT32_MAX;
};
struct NativePairFunction {
    uint32_t source=UINT32_MAX;
    lowir::SignatureId signature=lowir::kNoId;
    // Ordered source record identities. A missing record result means bool.
    std::vector<uint32_t> parameters;
    uint32_t result=UINT32_MAX;
    std::vector<NativePairCall> calls;
};
struct NativePairContracts {
    std::unordered_map<uint32_t,NativePairRecord> records;
    std::unordered_map<lowir::SymbolId,NativePairFunction> functions;
};
struct NativePairEffects {
    std::size_t inputs=0,arguments=0,calls=0,results=0,returns=0;
    std::size_t copies=0,padded_copies=0,field_copies=0;
};

// Precondition: the whole constructed program has passed the standard
// structural/type/SSA validator. Supply exact frontend and lowering IDs.
// This produces ordinary may-uninitialized graphs, NOT a safety decision.
// The existing CPU solver and slot_init_partition_diagnostics remain mandatory.
LowirSlotInitPartitions lower_native_strict_pair_partitions(
    const lowir::Program&,lowir::SymbolId,const NativePairContracts&,NativePairEffects&);

} // namespace cxc::gpu_compile

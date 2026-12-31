// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "lowir_slot_init_partitions.hpp"

namespace cxc::gpu_compile {

// Source identity and actual lowering keys, never inferred from a spelling.
// Link each outer forwarder to its single direct call instruction. Both
// backing-store readers are leaves and have no call.
struct NativeStringMethod {
    uint32_t source=UINT32_MAX;
    lowir::SymbolId symbol=lowir::kNoId;
    lowir::SignatureId signature=lowir::kNoId;
    lowir::InstId call=lowir::kNoId;
};
struct NativeStringContracts {
    enum Role : unsigned { Data, Size, StoreData, StoreSize, Count };
    NativeStringMethod methods[Count]{};
    uint32_t size=0,alignment=0;
    uint32_t storage_offset=UINT32_MAX,bytes_offset=UINT32_MAX;
    uint32_t size_offset=UINT32_MAX,empty_offset=UINT32_MAX;
};
struct NativeStringEffects {
    std::size_t inputs=0,calls=0,arguments=0,reads=0,branches=0,returns=0;
};

// Requires the standard structural/type/SSA validator and a separate,
// checked source proof for the entire family. No external caller, lifetime
// or payload read is admitted here. Require a successful CPU analysis and
// empty diagnostics for *each* of the four definition partitions.
LowirSlotInitPartitions lower_native_strict_string_partitions(
    const lowir::Program&,lowir::SymbolId,const NativeStringContracts&,NativeStringEffects&);

} // namespace cxc::gpu_compile

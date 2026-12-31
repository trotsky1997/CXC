// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "native_strict_pair_lowir.hpp"

namespace cxc::gpu_compile {

// Source/lowering identities for a single checked two-field record and a
// closed acyclic graph of mixed scalar, value and exclusive-output calls.
// Unknown, missing, table-only and repeated identities fail closed.
enum class NativeIntegralKind : uint8_t { unknown,none,boolean,op,u32,word,record,out_word,out_record,receiver };
struct NativeIntegralFunction {
    uint32_t source=UINT32_MAX;
    lowir::SignatureId signature=lowir::kNoId;
    std::vector<NativeIntegralKind> parameters;
    NativeIntegralKind result=NativeIntegralKind::unknown;
    std::vector<NativePairCall> calls;
    bool aggregate=false;
};
struct NativeIntegralContracts {
    NativePairRecord record;
    uint32_t record_id=UINT32_MAX;
    std::unordered_map<lowir::SymbolId,NativeIntegralFunction> functions;
};
struct NativeIntegralEffects {
    std::size_t inputs=0,record_inputs=0,outputs=0,output_checks=0;
    std::size_t copies=0,calls=0,arguments=0,output_calls=0,aggregate_calls=0;
    std::size_t returns=0,branches=0,switches=0,cases=0;
};

// Requires validate_constructed_program. Each output's referent starts
// uninitialized, even if the caller initialized it. All returns read the
// entire referent; all direct callees must satisfy that same postcondition.
// Run the CPU solver and diagnostics on every partition of EVERY contracted
// definition, including generated aggregates. This is not an acceptance API.
LowirSlotInitPartitions lower_native_strict_integral_partitions(
    const lowir::Program&,lowir::SymbolId,const NativeIntegralContracts&,NativeIntegralEffects&);

} // namespace cxc::gpu_compile

// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "native_strict_pair_lowir.hpp"
#include <string>

namespace cxc::gpu_compile {

// Source contracts for one complete padding-free record, scalar functions
// and direct returns of pointers to internally owned byte strings.
enum class NativeByteKind : uint8_t { unknown,none,boolean,byte,u32,record,receiver,text };
struct NativeByteRecord {
    uint32_t bytes=0,alignment=0;
    std::vector<uint32_t> fields,offsets;
};
struct NativeByteLiteral {
    lowir::InstId instruction=lowir::kNoId;
    lowir::SymbolId target=lowir::kNoId;
    std::string bytes; // decoded source contents, excluding final NUL
};
struct NativeByteFunction {
    uint32_t source=UINT32_MAX;
    lowir::SignatureId signature=lowir::kNoId;
    std::vector<NativeByteKind> parameters;
    NativeByteKind result=NativeByteKind::unknown;
    std::vector<NativePairCall> calls;
    std::vector<NativeByteLiteral> literals;
    bool aggregate=false;
};
struct NativeByteContracts {
    NativeByteRecord record;
    uint32_t record_id=UINT32_MAX;
    std::unordered_map<lowir::SymbolId,NativeByteFunction> functions;
};
struct NativeByteEffects {
    std::size_t inputs=0,outputs=0,output_checks=0;
    std::size_t copies=0,calls=0,arguments=0,aggregate_calls=0,record_calls=0;
    std::size_t returns=0,branches=0,switches=0,cases=0;
    std::size_t literals=0,literal_bytes=0,field_reads=0,field_writes=0;
};

// Requires validated LowIR, exact source contracts, and a successful CPU
// solve of every returned partition for EVERY definition, including the
// generated initializer. Never use structural success as an acceptance API.
LowirSlotInitPartitions lower_native_strict_byte_partitions(
    const lowir::Program&,lowir::SymbolId,const NativeByteContracts&,NativeByteEffects&);

} // namespace cxc::gpu_compile

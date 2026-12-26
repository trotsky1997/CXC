// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "lowir/program.h"
#include <cstddef>
#include <cstdint>
#include <string>

namespace cxc::gpu_compile {

// Exact source-derived identities, NOT inferred from symbol spelling.
// A caller of this LowIR phase must first bind the real selected SDK
// declarations and the single actual private lexical pointer variable.
// Machine/ABI/archive closure is a separate required phase.
struct NativeAllocationLifetimeIdentity {
    lowir::SymbolId function=lowir::kNoId;
    lowir::SymbolId allocate=lowir::kNoId;
    lowir::SymbolId release=lowir::kNoId;
    lowir::SlotId private_cell=lowir::kNoId;
};
struct NativeAllocationLifetimeLowir {
    std::string unsupported;
    lowir::InstId allocate=lowir::kNoId,release=lowir::kNoId,branch=lowir::kNoId;
    lowir::TempId result=lowir::kNoId;
    std::uint64_t extent=0;
    std::size_t cells=0,stores=0,loads=0,uses=0,branches=0,exit_paths=0,work=0;
    bool covered() const noexcept {return unsupported.empty() && exit_paths==2;}
};

// A deliberately closed lexical one-cell transaction. No arbitrary
// heap provenance, pointer casts, pointer aliases, memory accesses,
// external escape, loops or unchecked dynamic extent are admitted.
NativeAllocationLifetimeLowir check_native_allocation_lifetime_lowir(
    const lowir::Program&,const NativeAllocationLifetimeIdentity&);

// Body-only phase for direct unit tests, independent of provider/signature
// binding. Its result cannot authorize Strict on its own.
NativeAllocationLifetimeLowir check_native_allocation_lifetime_body(
    const lowir::FunctionBody&,lowir::SymbolId allocate,lowir::SymbolId release,lowir::SlotId private_cell);

}

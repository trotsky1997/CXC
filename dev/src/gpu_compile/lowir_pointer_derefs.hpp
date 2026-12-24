#pragma once

#include "gpu_compile/lowir_pointer_origins.hpp"
#include "lowir/program.h"

#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

enum class PointerDereferenceKind : std::uint8_t {
    explicit_null,
    nullable
};

enum class PointerAccessKind : std::uint8_t {
    load,
    store
};

// Advisory observation for an actual LowIR memory access. `location` is the
// access instruction's original source location; ids are original LowIR ids.
struct LowirPointerDereference {
    lowir::InstId instruction = lowir::kNoId;
    lowir::TempId address_temp = lowir::kNoId;
    lowir::DebugLocation location{0, 0, 0};
    PointerAccessKind access = PointerAccessKind::load;
    PointerDereferenceKind kind = PointerDereferenceKind::nullable;
    std::string source_file;
};

// Reports accesses whose address may be the explicit null value. Unknown-only
// provenance and unsupported address forms are omitted. This is read-only and
// does not affect Strict analysis or acceptance.
std::vector<LowirPointerDereference> lowir_pointer_dereferences(
    const lowir::FunctionBody& body, const LowirPointerOrigins& origins);

} } // namespace cxc::gpu_compile

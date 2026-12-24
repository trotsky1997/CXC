#pragma once

#include <cstdint>
#include <vector>

#include "lowir/program.h"

namespace cxc { namespace gpu_compile {

// The strongest power-of-two alignment known for a pointer temporary.
// A value of 1 means that no stronger alignment is known.
struct LowirPointerAlignmentRow
{
    lowir::TempId temp;
    std::uint32_t alignment;
};

struct LowirPointerAlignment
{
    std::vector<LowirPointerAlignmentRow> rows;
};

// Computes conservative alignment facts for pointer temporaries in a LowIR
// function body. Rows are emitted in TempId order for pointer-typed temps.
LowirPointerAlignment analyze_lowir_pointer_alignment(const lowir::FunctionBody& body);

} } // namespace cxc::gpu_compile

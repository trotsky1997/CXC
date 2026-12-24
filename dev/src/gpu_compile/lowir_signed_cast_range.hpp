#pragma once
#include "lowir_signed_range.hpp"

namespace cxc { namespace gpu_compile {

enum class SignedCastKind { sign_extend, zero_extend, truncate };

// Project a signed interpretation of an integer bit pattern. Unknown results
// retain the destination width when it is valid.
SignedRange project_signed_cast(SignedRange source, unsigned destination_width,
                                SignedCastKind kind);

// Resolve the source operand and conversion type from a LowIR instruction.
SignedRange lowir_signed_cast_range(const lowir::FunctionBody& body,
                                   const lowir::Instruction& inst,
                                   const std::vector<SignedRange>& temps);

} }

// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "coff_leaf_codegen.hpp"
#include "../lowir/program.h"

namespace cxc::gpu_compile {

// Compile one explicitly selected LowIR definition to a Win64 AMD64 COFF
// object. The source must be an ordinary X86_64/SysV integer compare/select
// leaf with three or four same-width arguments. The device follows the existing compare/select encoder.
Outcome<std::vector<std::uint8_t>> compile_coff_lowir_leaf(
    const lowir::Program& program, lowir::SymbolId symbol, Device requested);

} // namespace cxc::gpu_compile

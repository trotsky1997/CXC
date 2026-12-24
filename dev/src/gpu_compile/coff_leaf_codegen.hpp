// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "stages.hpp"
#include "integer_compare_select_codegen.hpp"
#include "integer_block_codegen.hpp"

namespace cxc::gpu_compile {
// Compile an ordinary typed integer compare/select function for the Windows
// x64 calling convention and return a relocatable AMD64 COFF object.
Outcome<std::vector<std::uint8_t>> compile_coff_compare_select(
    const std::string& symbol, std::uint8_t width, CompareOp predicate,
    std::uint8_t arity, Device requested);

// Compile a bounded integer block for the Windows x64 calling convention.
Outcome<std::vector<std::uint8_t>> compile_coff_integer_block(
    const std::string& symbol, const ::gpu_compile::IntegerBlockIR& ir, Device requested);
}

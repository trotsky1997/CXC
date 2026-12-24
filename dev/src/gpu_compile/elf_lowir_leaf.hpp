// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "../lowir/program.h"
#include "stages.hpp"

namespace cxc::gpu_compile {
Outcome<std::vector<std::uint8_t>> compile_elf_lowir_leaf(
    const lowir::Program& program, lowir::SymbolId symbol, Device requested);
}

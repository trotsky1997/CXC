// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "../lowir/program.h"
#include "stages.hpp"

namespace cxc::gpu_compile {
// A relocatable forwarding wrapper with the original register-only scalar ABI.
Outcome<std::vector<std::uint8_t>> compile_elf_direct_forward_call(
    const lowir::Program& program, lowir::SymbolId symbol, Device requested);
}

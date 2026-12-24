#pragma once
#include "gpu_compile/stages.hpp"
#include "lowir/program.h"
#include "native/target.h"
#include "native/x86/code_location.h"
#include <cstdint>
#include <string>
#include <vector>

namespace native {

enum class LeafObjectState : uint8_t { Unsupported, Ready, DeviceError };

// C++11 native-side bridge. Its C++17 implementation owns the optional stage
// and CUDA interfaces; no CUDA type or header enters normal native sources.
struct LeafObjectCode {
    LeafObjectState state = LeafObjectState::Unsupported;
    lowir::SymbolId symbol = lowir::kNoId;
    cxc::gpu_compile::Device used = cxc::gpu_compile::Device::cpu;
    std::vector<uint8_t> bytes;
    std::vector<CodeLocation> locations;
    uint32_t lowir_instructions = 0;
    std::string reason;
    uint32_t return_instructions = 0;
};

// This does not publish symbols, write objects or mutate the source Program.
// Ready bytes belong to exactly `symbol`; ObjectCompiler retains placement,
// object format, symbol/visibility, COMDAT, unwind and DWARF responsibilities.
LeafObjectCode generate_leaf_object_code(const lowir::Program& program,
    lowir::SymbolId symbol, Target selected_target, cxc::gpu_compile::Device requested);

} // namespace native

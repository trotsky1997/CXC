#pragma once

#include <vector>

#include "lowir/program.h"

namespace cxc { namespace gpu_compile {

// Effects directly represented by an atomic instruction. These facts do not
// establish synchronization, happens-before relationships or thread safety.
enum class AtomicMemoryEffect : unsigned char {
    Read,
    Write,
    ReadModifyWrite,
    Fence
};

enum class AtomicFenceKind : unsigned char {
    None,
    Thread,
    Signal
};

struct LowirAtomicOrderFact {
    lowir::InstId instruction = lowir::kNoId;
    lowir::Opcode opcode = lowir::Opcode::AtomicLoad;
    lowir::MemoryOrder order = lowir::MemoryOrder::Relaxed;
    AtomicMemoryEffect effect = AtomicMemoryEffect::Read;
    AtomicFenceKind fence = AtomicFenceKind::None;
};

// Collect facts for atomic operations and fences in the body's instruction
// storage. Instruction IDs retain their original indices. No control-flow
// reachability, aliasing or synchronization analysis is performed.
std::vector<LowirAtomicOrderFact> collect_lowir_atomic_order_facts(
    const lowir::FunctionBody& body);

} } // namespace cxc::gpu_compile

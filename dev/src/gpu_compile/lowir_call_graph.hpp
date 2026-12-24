#pragma once

#include "../lowir/program.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

// Function ids in this graph are lowir::SymbolId values. Only symbols that
// own an actual function definition are nodes. Calls are collected from those
// definitions' instruction streams; no call target is inferred from names,
// metadata, or data flow.
enum class LowirCallTargetKind : uint8_t {
    defined_function,
    unresolved,
    external_function,
    indirect
};

struct LowirCallEdge {
    lowir::SymbolId caller = lowir::kNoId;
    lowir::SymbolId callee = lowir::kNoId;
    lowir::InstId instruction = lowir::kNoId;
    LowirCallTargetKind target_kind = LowirCallTargetKind::indirect;
};

enum class LowirCallComponentKind : uint8_t { acyclic, recursive };

struct LowirCallComponent {
    LowirCallComponentKind kind = LowirCallComponentKind::acyclic;
    std::vector<lowir::SymbolId> functions;
};

struct LowirCallGraph {
    std::vector<lowir::SymbolId> functions;
    std::vector<LowirCallEdge> edges;
    std::vector<LowirCallComponent> components;
    // True when a direct edge stays within one recursive SCC, including a
    // self-edge. Indirect and external calls are explicitly represented but
    // do not participate in SCC classification.
    std::vector<uint8_t> recursive_edges;
};

LowirCallGraph build_lowir_call_graph(const lowir::Program& program);

} }

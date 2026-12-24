#pragma once

#include "lowir_fold.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

enum class ConstState : std::uint8_t {
    known, unknown, unsupported, invalid, overflow
};

struct ConstFact {
    ConstState state = ConstState::unknown;
    std::optional<std::uint64_t> value;
};

struct ConstInstFact {
    lowir::InstId instruction = lowir::kNoId;
    lowir::TempId result = lowir::kNoId;
    ConstFact fact;
};

struct ConstPropResult {
    Device requested = Device::automatic;
    Device used = Device::cpu;
    bool fallback = false;
    bool converged = false;
    bool limit_reached = false;
    std::size_t rounds = 0;
    std::size_t fold_batches = 0;
    std::vector<ConstFact> temps; // Indexed by original TempId.
    std::vector<ConstInstFact> instructions; // Original instruction order.
    std::string error;
    explicit operator bool() const noexcept { return error.empty(); }
};

// Computes integer facts for the whole body without changing the IR. Phi
// operands are read from the instruction's extra operand list. No edge is
// considered unreachable. The bound counts propagation rounds after seeding.
ConstPropResult constprop_lowir(const lowir::FunctionBody& body,
                               Device requested, std::size_t max_rounds = 64);

} } // namespace cxc::gpu_compile

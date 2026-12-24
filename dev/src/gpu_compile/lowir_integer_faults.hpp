#pragma once

#include "lowir_constprop.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

enum class IntegerFaultKind : std::uint8_t {
    divide_by_zero,
    signed_divide_overflow,
    shift_count_outside_width
};

enum class IntegerEvidenceKind : std::uint8_t {
    unknown,
    literal,
    constant_fact
};

struct IntegerOperandEvidence {
    IntegerEvidenceKind kind = IntegerEvidenceKind::unknown;
    std::uint64_t bits = 0; // Operand bits, restricted to the operation width.
};

struct LowirIntegerFault {
    IntegerFaultKind kind = IntegerFaultKind::divide_by_zero;
    lowir::BlockId block = lowir::kNoId;
    lowir::InstId instruction = lowir::kNoId;
    std::uint8_t width = 0;
    IntegerOperandEvidence lhs;
    IntegerOperandEvidence rhs;
    lowir::DebugLocation location{};
    std::string source_file;
};

// Observations describe active instructions in layout order. They do not
// establish that an instruction is reachable or that unreported operations
// are fault-free. Constant facts are used only after convergence.
std::vector<LowirIntegerFault> lowir_integer_faults(
    const lowir::Program& program, const lowir::FunctionBody& body,
    const ConstPropResult& constants);

} } // namespace cxc::gpu_compile

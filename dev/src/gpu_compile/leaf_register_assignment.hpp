#pragma once

#include "lowir_register_intervals.hpp"
#include <cstdint>
#include <vector>

namespace cxc::gpu_compile {

// Architectural x86-64 register numbers, as used in ModRM/REX encoding.
enum class LeafRegister : std::uint8_t {
    rax = 0, rcx = 1, rdx = 2, rbx = 3, rsp = 4, rbp = 5,
    rsi = 6, rdi = 7, r8 = 8, r9 = 9, r10 = 10, r11 = 11
};
enum class LeafIntegerAbi { sysv_x86_64, windows_x64, unsupported };
enum class LeafAssignmentStatus { assigned, cpu_backend_required };

struct LeafRegisterAssignment {
    lowir::TempId value;
    LeafRegister reg;
};
struct LeafRegisterPlan {
    LeafAssignmentStatus status = LeafAssignmentStatus::cpu_backend_required;
    const char* reason = "unsupported function";
    std::vector<LeafRegisterAssignment> assignments;
    lowir::TempId return_value = lowir::kNoId;
    LeafRegister result_register = LeafRegister::rax;

    // Lookup uses the original LowIR TempId. False means no assignment exists.
    bool find(lowir::TempId value, LeafRegister& reg) const;
};

// The emitter must classify each instruction by InstId. A certified instruction
// uses only its explicit operands and destination, and preserves all other
// assigned registers. It must handle any required copies and destructive
// two-address operations without overwriting live values. Calls, implicit
// register clobbers, unsupported operations and control transfers are rejected.
enum class LeafInstructionEffect {
    unsupported, preserves_other_registers, integer_return, clobbers_registers
};

// Low-level allocation entry point. Intervals use inclusive positions and must
// describe a single straight-line block. Parameter TempIds are [0, parameter_count).
LeafRegisterPlan assign_leaf_intervals(const LowirRegisterIntervals& intervals,
                                       std::uint32_t parameter_count,
                                       LeafIntegerAbi abi);

// Caller integration: after computing LowirLiveness, provide one effect per
// body.instructions entry from the same instruction selection used by the
// native leaf emitter. Certify integer_return only for a supported return of
// one integer temporary. On cpu_backend_required, invoke the existing CPU
// backend. On success, use find(original_temp_id, reg) for each operand and
// destination, and copy return_value to result_register before returning if
// necessary. Preserve incoming parameter registers until their last use.
// The emitter must honor operand widths and the selected ABI's integer rules.
LeafRegisterPlan assign_leaf_registers(const lowir::FunctionBody& body,
                                      const LowirLiveness& liveness,
                                      LeafIntegerAbi abi,
                                      const std::vector<LeafInstructionEffect>& effects);

} // namespace cxc::gpu_compile

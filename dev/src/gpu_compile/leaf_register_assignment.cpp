#include "leaf_register_assignment.hpp"
#include "lowir_use_def.hpp"
#include <algorithm>
#include <array>
#include <limits>
#include <unordered_set>

namespace cxc::gpu_compile {
namespace {
constexpr std::size_t max_values = 256;
constexpr std::size_t max_instructions = 1024;
constexpr std::array<LeafRegister, 6> sysv_args = {
    LeafRegister::rdi, LeafRegister::rsi, LeafRegister::rdx,
    LeafRegister::rcx, LeafRegister::r8, LeafRegister::r9
};
constexpr std::array<LeafRegister, 4> windows_args = {
    LeafRegister::rcx, LeafRegister::rdx, LeafRegister::r8, LeafRegister::r9
};
// Caller-saved on both ABIs and disjoint from both sets of argument registers.
constexpr std::array<LeafRegister, 3> scratch = {
    LeafRegister::r10, LeafRegister::r11, LeafRegister::rax
};

// Only the two concrete leaf-order roles below instantiate this private
// heap mechanic. max_values bounds owner size before sorting, and
// root < end/2 makes both child arithmetic and accesses bounded.
// No scratch allocation or public algorithm facade.
template<class Record,class Before>
void sift_leaf_order(std::vector<Record>& records,std::size_t root,
                     std::size_t end,Before before) {
    while(root<end/2) {
        std::size_t child=root*2+1;
        if(child+1<end && before(records[child],records[child+1])) ++child;
        if(!before(records[root],records[child])) break;
        const Record saved=records[root];
        records[root]=records[child];records[child]=saved;root=child;
    }
}
template<class Record,class Before>
void order_leaf_records(std::vector<Record>& records,Before before) {
    const std::size_t n=records.size();
    for(std::size_t root=n/2;root!=0;) sift_leaf_order(records,--root,n,before);
    for(std::size_t end=n;end>1;) {
        --end;
        const Record saved=records[0];
        records[0]=records[end];records[end]=saved;
        sift_leaf_order(records,0,end,before);
    }
}
bool interval_before(const RegisterInterval& a,const RegisterInterval& b) {
    if(a.first!=b.first) return a.first<b.first;
    return a.value<b.value;
}
bool assignment_before(const LeafRegisterAssignment& a,const LeafRegisterAssignment& b) {
    return a.value<b.value;
}

LeafRegisterPlan fallback(const char* reason) {
    LeafRegisterPlan plan;
    plan.reason = reason;
    return plan;
}

bool argument_register(LeafIntegerAbi abi, std::uint32_t index, LeafRegister& reg) {
    if (abi == LeafIntegerAbi::sysv_x86_64 && index < sysv_args.size()) {
        reg = sysv_args[index];
        return true;
    }
    if (abi == LeafIntegerAbi::windows_x64 && index < windows_args.size()) {
        reg = windows_args[index];
        return true;
    }
    return false;
}

bool integer_type(lowir::Type type) {
    const auto kind = type.kind();
    return kind == lowir::TypeKind::I32 || kind == lowir::TypeKind::U32 ||
           kind == lowir::TypeKind::I64 || type.is_pointer();
}
} // namespace

bool LeafRegisterPlan::find(lowir::TempId value, LeafRegister& reg) const {
    if (status != LeafAssignmentStatus::assigned) return false;
    for (const auto& assignment : assignments) {
        if (assignment.value == value) {
            reg = assignment.reg;
            return true;
        }
    }
    return false;
}

LeafRegisterPlan assign_leaf_intervals(const LowirRegisterIntervals& input,
                                       std::uint32_t parameter_count,
                                       LeafIntegerAbi abi) {
    if (abi != LeafIntegerAbi::sysv_x86_64 && abi != LeafIntegerAbi::windows_x64)
        return fallback("unsupported ABI");
    LeafRegister unused{};
    if (parameter_count && !argument_register(abi, parameter_count - 1, unused))
        return fallback("stack arguments require CPU backend");
    if (input.intervals.size() > max_values)
        return fallback("temporary limit exceeded");

    // Sort a copy so callers need not depend on interval ordering.
    auto intervals = input.intervals;
    order_leaf_records(intervals,interval_before);
    std::unordered_set<lowir::TempId> seen;
    std::array<bool, 6> parameters_seen{};
    std::array<bool, 3> occupied{};
    std::array<std::uint32_t, 3> last{};
    LeafRegisterPlan plan;
    for (const auto& interval : intervals) {
        if (interval.value == lowir::kNoId || !seen.insert(interval.value).second ||
            interval.first > interval.last || interval.last == UINT32_MAX)
            return fallback("invalid or duplicate interval");
        if (interval.type != RegisterClass::integer || interval.crosses_block)
            return fallback("non-integer or cross-block value");
        if (interval.parameter != (interval.value < parameter_count))
            return fallback("inconsistent parameter interval");
        LeafRegister reg{};
        if (interval.parameter) {
            if (interval.first != 0 || !argument_register(abi, interval.value, reg))
                return fallback("invalid parameter interval");
            parameters_seen[interval.value] = true;
        } else {
            bool found = false;
            for (std::size_t i = 0; i < scratch.size(); ++i) {
                // Equal endpoints overlap. An emitter may need both values
                // simultaneously at the instruction defining the new value.
                if (!occupied[i] || last[i] < interval.first) {
                    occupied[i] = true;
                    last[i] = interval.last;
                    reg = scratch[i];
                    found = true;
                    break;
                }
            }
            if (!found) return fallback("register spill requires CPU backend");
        }
        plan.assignments.push_back({interval.value, reg});
    }
    for (std::uint32_t i = 0; i < parameter_count; ++i)
        if (!parameters_seen[i]) return fallback("missing parameter interval");
    order_leaf_records(plan.assignments,assignment_before);
    plan.status = LeafAssignmentStatus::assigned;
    plan.reason = nullptr;
    return plan;
}

LeafRegisterPlan assign_leaf_registers(const lowir::FunctionBody& body,
                                      const LowirLiveness& liveness,
                                      LeafIntegerAbi abi,
                                      const std::vector<LeafInstructionEffect>& effects) {
    if (body.layout.size() != 1 || body.blocks.size() != 1)
        return fallback("complex control flow requires CPU backend");
    if (body.temps.size() > max_values || body.instructions.size() > max_instructions ||
        body.parameter_count > body.temps.size())
        return fallback("function exceeds leaf limits");
    if (effects.size() != body.instructions.size())
        return fallback("instruction effects are incomplete");
    for (const auto& temp : body.temps)
        if (!integer_type(temp.type)) return fallback("unsupported temporary type");

    auto uses = lower_use_def(body);
    if (!uses) return fallback("invalid use/def information");
    const auto& mapping = uses.value;
    const auto& input = mapping.input;
    const auto count = mapping.instruction_ids.size();
    if (!count || count != input.definitions.size() ||
        input.operand_offsets.size() != count + 1 ||
        input.operand_offsets.back() != input.operands.size())
        return fallback("invalid instruction mapping");
    lowir::TempId returned = lowir::kNoId;
    for (std::size_t i = 0; i < count; ++i) {
        const auto id = mapping.instruction_ids[i];
        if (id >= effects.size() || body.instructions[id].op == lowir::Opcode::Phi)
            return fallback("unsupported instruction");
        const auto begin = input.operand_offsets[i];
        const auto end = input.operand_offsets[i + 1];
        if (begin > end || end > input.operands.size())
            return fallback("invalid operand mapping");
        if (i + 1 == count) {
            if (effects[id] != LeafInstructionEffect::integer_return || end - begin != 1 ||
                input.definitions[i] != use_def_unresolved)
                return fallback("return must use one integer temporary");
            returned = input.operands[begin];
            if (returned >= body.temps.size()) return fallback("invalid return temporary");
        } else if (effects[id] != LeafInstructionEffect::preserves_other_registers) {
            return fallback("unsupported instruction or register clobber");
        }
    }
    auto intervals = register_intervals(body, liveness);
    if (!intervals) return fallback("invalid register intervals");
    auto plan = assign_leaf_intervals(intervals.value, body.parameter_count, abi);
    if (plan.status != LeafAssignmentStatus::assigned) return plan;
    LeafRegister reg{};
    if (!plan.find(returned, reg)) return fallback("return temporary has no assignment");
    plan.return_value = returned;
    return plan;
}
} // namespace cxc::gpu_compile

#include "gpu_compile/leaf_register_assignment.hpp"
#include <cassert>

using namespace cxc::gpu_compile;

namespace {
RegisterInterval integer(std::uint32_t id, std::uint32_t first, std::uint32_t last,
                         bool parameter = false) {
    return {static_cast<lowir::TempId>(id), RegisterClass::integer, first, last, false, parameter};
}
LeafRegister reg_for(const LeafRegisterPlan& plan, lowir::TempId id) {
    LeafRegister reg{};
    const bool found = plan.find(id, reg);
    assert(found);
    return reg;
}
void test_argument_registers() {
    LowirRegisterIntervals intervals;
    for (std::uint32_t i = 0; i < 6; ++i) intervals.intervals.push_back(integer(i, 0, 10, true));
    auto sysv = assign_leaf_intervals(intervals, 6, LeafIntegerAbi::sysv_x86_64);
    assert(sysv.status == LeafAssignmentStatus::assigned);
    const LeafRegister expected[] = {LeafRegister::rdi, LeafRegister::rsi, LeafRegister::rdx,
                                    LeafRegister::rcx, LeafRegister::r8, LeafRegister::r9};
    for (std::uint32_t i = 0; i < 6; ++i) assert(reg_for(sysv, i) == expected[i]);
    assert(assign_leaf_intervals(intervals, 6, LeafIntegerAbi::windows_x64).status ==
           LeafAssignmentStatus::cpu_backend_required);
    intervals.intervals.resize(4);
    auto win = assign_leaf_intervals(intervals, 4, LeafIntegerAbi::windows_x64);
    assert(win.status == LeafAssignmentStatus::assigned);
    const LeafRegister win_expected[] = {LeafRegister::rcx, LeafRegister::rdx,
                                        LeafRegister::r8, LeafRegister::r9};
    for (std::uint32_t i = 0; i < 4; ++i) assert(reg_for(win, i) == win_expected[i]);
}
void test_overlap_and_reuse() {
    LowirRegisterIntervals intervals;
    intervals.intervals = {integer(14, 8, 9), integer(8, 1, 4), integer(11, 3, 6),
                           integer(20, 4, 7)};
    auto plan = assign_leaf_intervals(intervals, 0, LeafIntegerAbi::sysv_x86_64);
    assert(plan.status == LeafAssignmentStatus::assigned);
    assert(reg_for(plan, 8) != reg_for(plan, 11));
    assert(reg_for(plan, 8) != reg_for(plan, 20)); // Inclusive endpoint.
    assert(reg_for(plan, 11) != reg_for(plan, 20));
    assert(reg_for(plan, 14) == reg_for(plan, 8));
    assert(plan.result_register == LeafRegister::rax);
    LeafRegister unused{};
    assert(!plan.find(0, unused));
}
void test_spill_and_rejection() {
    LowirRegisterIntervals intervals;
    intervals.intervals = {integer(0, 1, 5), integer(1, 2, 5),
                           integer(2, 3, 5), integer(3, 4, 5)};
    auto plan = assign_leaf_intervals(intervals, 0, LeafIntegerAbi::windows_x64);
    assert(plan.status == LeafAssignmentStatus::cpu_backend_required);
    assert(plan.assignments.empty());
    intervals.intervals.pop_back();
    intervals.intervals[1].crosses_block = true;
    assert(assign_leaf_intervals(intervals, 0, LeafIntegerAbi::windows_x64).status ==
           LeafAssignmentStatus::cpu_backend_required);
    intervals.intervals[1].crosses_block = false;
    intervals.intervals[1].type = RegisterClass::floating;
    assert(assign_leaf_intervals(intervals, 0, LeafIntegerAbi::windows_x64).status ==
           LeafAssignmentStatus::cpu_backend_required);
    intervals.intervals[1] = integer(0, 2, 5);
    assert(assign_leaf_intervals(intervals, 0, LeafIntegerAbi::windows_x64).status ==
           LeafAssignmentStatus::cpu_backend_required);
    assert(assign_leaf_intervals(intervals, 0, LeafIntegerAbi::unsupported).status ==
           LeafAssignmentStatus::cpu_backend_required);
}
void test_complex_body_rejected() {
    lowir::FunctionBody body;
    LowirLiveness liveness;
    body.layout.resize(2);
    auto plan = assign_leaf_registers(body, liveness, LeafIntegerAbi::sysv_x86_64, {});
    assert(plan.status == LeafAssignmentStatus::cpu_backend_required);
}
} // namespace

int main() {
    test_argument_registers();
    test_overlap_and_reuse();
    test_spill_and_rejection();
    test_complex_body_rejected();
}

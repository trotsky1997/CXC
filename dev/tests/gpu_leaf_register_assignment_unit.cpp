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
    assert(plan.assignments.size()==4 && plan.assignments[0].value==8 && plan.assignments[1].value==11 && plan.assignments[2].value==14 && plan.assignments[3].value==20);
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
void test_bounded_order() {
    LowirRegisterIntervals intervals;
    // The first order must reverse the caller's unsorted copy. The second
    // must publish value-sorted records. All disjoint inclusive ranges may
    // reuse the same first scratch register; the input must not be mutated.
    for (std::uint32_t id=256; id!=0;) {
        --id;
        intervals.intervals.push_back(integer(id,2*id+1,2*id+1));
    }
    const auto plan=assign_leaf_intervals(intervals,0,LeafIntegerAbi::sysv_x86_64);
    assert(plan.status==LeafAssignmentStatus::assigned && plan.assignments.size()==256);
    for (std::uint32_t i=0;i<256;++i) {
        assert(intervals.intervals[i].value==255-i);
        assert(plan.assignments[i].value==i && plan.assignments[i].reg==LeafRegister::r10);
    }
    intervals.intervals.push_back(integer(256,513,513));
    const auto over=assign_leaf_intervals(intervals,0,LeafIntegerAbi::sysv_x86_64);
    assert(over.status==LeafAssignmentStatus::cpu_backend_required && over.assignments.empty());

    intervals.intervals={integer(9,7,7),integer(1,7,7),integer(5,7,7)};
    const auto tied=assign_leaf_intervals(intervals,0,LeafIntegerAbi::sysv_x86_64);
    assert(tied.status==LeafAssignmentStatus::assigned && tied.assignments.size()==3);
    assert(tied.assignments[0].value==1 && tied.assignments[0].reg==LeafRegister::r10);
    assert(tied.assignments[1].value==5 && tied.assignments[1].reg==LeafRegister::r11);
    assert(tied.assignments[2].value==9 && tied.assignments[2].reg==LeafRegister::rax);
    intervals.intervals[2]=integer(1,7,7);
    const auto duplicate=assign_leaf_intervals(intervals,0,LeafIntegerAbi::sysv_x86_64);
    assert(duplicate.status==LeafAssignmentStatus::cpu_backend_required && duplicate.assignments.empty());
}
// The actual public leaf allocator consumes written LowIR records, an
// already-known liveness input and certified instruction effects. This
// fixture is a two-instruction literal binary and return, not a substitute
// builder or analyzer.
void test_straight_line_composition() {
    lowir::FunctionBody body;
    const auto i32=lowir::Type::scalar(lowir::TypeKind::I32);
    body.temps.push_back(lowir::Temp{0,i32,0,lowir::TempKind::Plain});
    body.blocks.push_back(lowir::Block{0,0,1,lowir::BlockKind::Plain});
    body.layout.push_back(0);
    body.literals.push_back(lowir::Literal{1,0});
    body.literals.push_back(lowir::Literal{2,0});
    lowir::Instruction binary{};
    binary.op=lowir::Opcode::Binary;binary.sub=static_cast<std::uint8_t>(lowir::BinaryOp::Add);
    binary.order=lowir::MemoryOrder::Relaxed;binary.result=0;binary.next=1;binary.type=i32;
    binary.ops[0]=lowir::Value::make(lowir::ValueKind::Integer,0);
    binary.ops[1]=lowir::Value::make(lowir::ValueKind::Integer,1);
    binary.ops[2]=lowir::Value::none();
    body.instructions.push_back(binary);
    lowir::Instruction ret{};
    ret.op=lowir::Opcode::Return;ret.order=lowir::MemoryOrder::Relaxed;
    ret.result=lowir::kNoId;ret.next=lowir::kNoId;ret.type=i32;
    ret.ops[0]=lowir::Value::temp(0);ret.ops[1]=lowir::Value::none();ret.ops[2]=lowir::Value::none();
    body.instructions.push_back(ret);
    LowirLiveness live;live.block_ids={0};live.live_in.resize(1);live.live_out.resize(1);
    std::vector<LeafInstructionEffect> effects={LeafInstructionEffect::preserves_other_registers,
                                               LeafInstructionEffect::integer_return};
    const auto plan=assign_leaf_registers(body,live,LeafIntegerAbi::sysv_x86_64,effects);
    assert(plan.status==LeafAssignmentStatus::assigned && plan.assignments.size()==1);
    assert(plan.return_value==0 && plan.result_register==LeafRegister::rax && reg_for(plan,0)==LeafRegister::r10);
    effects[0]=LeafInstructionEffect::clobbers_registers;
    const auto clobber=assign_leaf_registers(body,live,LeafIntegerAbi::sysv_x86_64,effects);
    assert(clobber.status==LeafAssignmentStatus::cpu_backend_required && clobber.assignments.empty());
    effects.resize(1);
    const auto incomplete=assign_leaf_registers(body,live,LeafIntegerAbi::sysv_x86_64,effects);
    assert(incomplete.status==LeafAssignmentStatus::cpu_backend_required && incomplete.assignments.empty());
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
    test_bounded_order();
    test_straight_line_composition();
    test_complex_body_rejected();
}

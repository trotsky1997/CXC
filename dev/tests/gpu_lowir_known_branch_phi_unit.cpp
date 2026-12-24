// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_known_branch_rewrite.hpp"
#include "gpu_lowir_rewrite_fixture.hpp"
#include <vector>

using namespace cxc::gpu_compile;
using namespace rewrite_test;
namespace {
void retained_and_removed_inputs() {
    lowir::Program p;auto symbol=function(p);lowir::FunctionBuilder b(p,symbol);
    auto entry=b.add_block(name(p,"entry")),live=b.add_block(name(p,"live")),
        merge=b.add_block(name(p,"merge"));
    b.place_block(entry);b.place_block(live);b.place_block(merge);
    const auto i32=lowir::Type::scalar(lowir::TypeKind::I32);
    b.set_insertion_block(entry);
    b.set_current_location({name(p,"phi.cpp"),12,3,0});
    b.branch(b.integer(1),live,merge);const auto branch=b.last_instruction(entry);
    b.set_insertion_block(live);b.jump(merge);
    b.set_insertion_block(merge);
    auto phi=lowir::make_instruction(lowir::Opcode::Phi,i32);
    const lowir::Value inputs[]={b.integer(11),lowir::Value::block(entry),
        b.integer(42),lowir::Value::block(live)};
    phi.extra_first=b.add_operands(inputs,4);phi.extra_count=4;
    auto value=b.append_value(phi,i32,name(p,"phi"));
    auto second=lowir::make_instruction(lowir::Opcode::Phi,i32);
    const lowir::Value reverse[]={b.integer(7),lowir::Value::block(live),
        b.integer(9),lowir::Value::block(entry)};
    second.extra_first=b.add_operands(reverse,4);second.extra_count=4;
    auto value2=b.append_value(second,i32,name(p,"second"));
    b.ret(i32,lowir::Value::temp(value));b.finish();
    auto& actual=body(p,symbol);
    const auto first_id=actual.temps[value].def,second_id=actual.temps[value2].def;
    const auto old_first=actual.instructions[first_id],old_second=actual.instructions[second_id];
    const auto old_branch=actual.instructions[branch];
    const auto old_layout=actual.layout;
    const auto old_operands=actual.operands;
    const auto count=actual.instructions.size();
    auto result=rewrite_lowir_known_branches(actual,Device::cpu);
    require(result && result.rewritten==1 && result.skipped==0);
    const auto& jump=actual.instructions[branch];
    require(jump.op==lowir::Opcode::Jump && jump.ops[0]==lowir::Value::block(live));
    require(jump.location==old_branch.location && jump.next==old_branch.next);
    require(actual.layout==old_layout && actual.instructions.size()==count);
    require(actual.temps[value].def==first_id && actual.temps[value2].def==second_id);
    const auto& first=actual.instructions[first_id];
    const auto& last=actual.instructions[second_id];
    require(first.op==lowir::Opcode::Phi && first.extra_count==2 && first.location==old_first.location && first.next==old_first.next);
    require(last.op==lowir::Opcode::Phi && last.extra_count==2 && last.location==old_second.location && last.next==old_second.next);
    require(actual.operands[first.extra_first]==inputs[2] && actual.operands[first.extra_first+1]==inputs[3]);
    require(actual.operands[last.extra_first]==reverse[0] && actual.operands[last.extra_first+1]==reverse[1]);
    for(std::size_t i=0;i<old_operands.size();++i) require(actual.operands[i]==old_operands[i]);
    auto again=rewrite_lowir_known_branches(actual,Device::cpu);
    require(again && again.rewritten==0);
}
void single_input_phi_keeps_branch() {
    lowir::Program p;auto symbol=function(p);lowir::FunctionBuilder b(p,symbol);
    auto entry=b.add_block(name(p,"entry")),yes=b.add_block(name(p,"yes")),no=b.add_block(name(p,"no"));
    b.place_block(entry);b.place_block(yes);b.place_block(no);
    const auto i32=lowir::Type::scalar(lowir::TypeKind::I32);
    b.set_insertion_block(entry);b.branch(b.integer(0),yes,no);const auto branch=b.last_instruction(entry);
    b.set_insertion_block(yes);
    auto phi=lowir::make_instruction(lowir::Opcode::Phi,i32);
    const lowir::Value inputs[]={b.integer(3),lowir::Value::block(entry)};
    phi.extra_first=b.add_operands(inputs,2);phi.extra_count=2;
    auto value=b.append_value(phi,i32,name(p,"phi"));b.ret(i32,lowir::Value::temp(value));
    b.set_insertion_block(no);b.ret(i32,b.integer(0));b.finish();
    auto& actual=body(p,symbol);const auto id=actual.temps[value].def;
    const auto original=actual.instructions[id];const auto operands=actual.operands;
    auto result=rewrite_lowir_known_branches(actual,Device::cpu);
    require(result && result.rewritten==0 && result.skipped==1);
    require(actual.instructions[branch].op==lowir::Opcode::Branch);
    require(actual.instructions[id].extra_first==original.extra_first && actual.instructions[id].extra_count==2);
    require(actual.operands==operands);
}
void malformed_phi_is_atomic() {
    lowir::Program p;auto symbol=function(p);lowir::FunctionBuilder b(p,symbol);
    auto entry=b.add_block(name(p,"entry")),live=b.add_block(name(p,"live")),merge=b.add_block(name(p,"merge"));
    b.place_block(entry);b.place_block(live);b.place_block(merge);
    const auto i32=lowir::Type::scalar(lowir::TypeKind::I32);
    b.set_insertion_block(entry);b.branch(b.integer(1),live,merge);auto branch=b.last_instruction(entry);
    b.set_insertion_block(live);b.jump(merge);
    b.set_insertion_block(merge);
    const lowir::Value inputs[]={b.integer(1),lowir::Value::block(entry),b.integer(2),lowir::Value::block(live)};
    auto phi=lowir::make_instruction(lowir::Opcode::Phi,i32);
    phi.extra_first=b.add_operands(inputs,4);phi.extra_count=4;
    auto first=b.append_value(phi,i32,name(p,"first"));
    phi.extra_first=b.add_operands(inputs,4);phi.extra_count=4;
    auto second=b.append_value(phi,i32,name(p,"second"));
    b.ret(i32,lowir::Value::temp(first));b.finish();
    auto& actual=body(p,symbol);const auto first_id=actual.temps[first].def,second_id=actual.temps[second].def;
    // Duplicate the predecessor in the second Phi. Analysis may also reject
    // malformed IR, in which case the body must still remain untouched.
    const auto offset=actual.instructions[second_id].extra_first;
    actual.operands[offset+3]=lowir::Value::block(entry);
    const auto operands=actual.operands;
    const auto first_offset=actual.instructions[first_id].extra_first;
    auto result=rewrite_lowir_known_branches(actual,Device::cpu);
    require(result.rewritten==0);
    require(actual.instructions[branch].op==lowir::Opcode::Branch);
    require(actual.instructions[first_id].extra_first==first_offset && actual.instructions[first_id].extra_count==4);
    require(actual.operands==operands);
}
}
int main() {
    retained_and_removed_inputs();
    single_input_phi_keeps_branch();
    malformed_phi_is_atomic();
}

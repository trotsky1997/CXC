// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_known_branch_rewrite.hpp"
#include "gpu_compile/native_compile_facts.hpp"
#include "gpu_lowir_rewrite_fixture.hpp"
using namespace cxc::gpu_compile;
using namespace rewrite_test;
namespace {
void constant_temp_condition_and_location() {
    lowir::Program p;auto symbol=function(p);lowir::FunctionBuilder b(p,symbol);
    auto entry=b.add_block(name(p,"entry")),yes=b.add_block(name(p,"yes")),no=b.add_block(name(p,"no"));
    b.place_block(entry);b.place_block(no);b.place_block(yes);b.set_insertion_block(entry);
    const auto i32=lowir::Type::scalar(lowir::TypeKind::I32);
    auto condition=b.binary(lowir::BinaryOp::Add,i32,b.integer(20),b.integer(22),name(p,"condition"));
    auto copy=unary(b,lowir::Opcode::Copy,i32,lowir::Value::temp(condition),"copy");
    b.set_current_location({name(p,"branch.cpp"),19,7,0});
    b.branch(lowir::Value::temp(copy),yes,no);auto branch=b.last_instruction(entry);
    b.set_insertion_block(yes);b.ret(i32,b.integer(42));
    b.set_insertion_block(no);b.ret(i32,b.integer(0));b.finish();auto& actual=body(p,symbol);
    const auto original=actual.instructions[branch],yes_ret=actual.instructions[actual.blocks[yes].last];
    const auto layout=actual.layout;const auto temp_count=actual.temps.size();
    auto result=rewrite_lowir_known_branches(actual,Device::cpu);
    require(result && result.rewritten==1 && result.skipped==0 && result.cfg_batches==1);
    const auto& jump=actual.instructions[branch];
    require(jump.op==lowir::Opcode::Jump && jump.ops[0]==lowir::Value::block(yes));
    require(jump.ops[1].is(lowir::ValueKind::None) && jump.ops[2].is(lowir::ValueKind::None));
    require(jump.location==original.location && jump.next==original.next && jump.type==original.type);
    require(actual.blocks[entry].last==branch && actual.layout==layout && actual.temps.size()==temp_count);
    require(actual.instructions[actual.blocks[yes].last].ops[0]==yes_ret.ops[0]);
    require(actual.blocks[no].first!=lowir::kNoId); // No unreachable-block removal.
}
void phi_edge_policy(bool phi_in_untaken) {
    lowir::Program p;auto symbol=function(p);lowir::FunctionBuilder b(p,symbol);
    auto entry=b.add_block(name(p,"entry")),yes=b.add_block(name(p,"yes")),no=b.add_block(name(p,"no"));
    b.place_block(entry);b.place_block(yes);b.place_block(no);b.set_insertion_block(entry);
    const auto i32=lowir::Type::scalar(lowir::TypeKind::I32);
    b.branch(b.integer(1),yes,no);auto branch=b.last_instruction(entry);
    const auto phi_block=phi_in_untaken?no:yes,plain_block=phi_in_untaken?yes:no;
    b.set_insertion_block(phi_block);
    auto phi=lowir::make_instruction(lowir::Opcode::Phi,i32);
    const lowir::Value inputs[]={b.integer(42),lowir::Value::block(entry)};
    phi.extra_first=b.add_operands(inputs,2);phi.extra_count=2;
    auto value=b.append_value(phi,i32,name(p,"phi"));
    b.ret(i32,lowir::Value::temp(value));
    b.set_insertion_block(plain_block);b.ret(i32,b.integer(42));b.finish();
    auto& actual=body(p,symbol);const auto before=actual.operands;
    const auto phi_id=actual.temps[value].def;
    const auto phi_before=actual.instructions[phi_id];
    auto result=rewrite_lowir_known_branches(actual,Device::cpu);require(result);
    require(result.rewritten==(phi_in_untaken?0u:1u));
    require(actual.instructions[branch].op==(phi_in_untaken?lowir::Opcode::Branch:lowir::Opcode::Jump));
    require(actual.operands==before && actual.instructions[phi_id].extra_first==phi_before.extra_first &&
        actual.instructions[phi_id].extra_count==phi_before.extra_count);
}
void unknown_shared_target_and_flagged() {
    for(unsigned mode=0;mode<4;++mode) {
        lowir::Program p;auto symbol=function(p,mode==0);lowir::FunctionBuilder b(p,symbol);
        auto entry=b.add_block(name(p,"entry")),yes=b.add_block(name(p,"yes")),no=b.add_block(name(p,"no"));
        b.place_block(entry);b.place_block(yes);b.place_block(no);b.set_insertion_block(entry);
        const auto i32=lowir::Type::scalar(lowir::TypeKind::I32);
        b.branch(mode==0?lowir::Value::temp(b.parameter(0)):b.integer(mode==3?0:1),yes,mode==1?yes:no);
        auto branch=b.last_instruction(entry);
        b.set_insertion_block(yes);b.ret(i32,b.integer(42));
        b.set_insertion_block(no);b.ret(i32,b.integer(0));b.finish();
        auto& actual=body(p,symbol);if(mode==2)actual.instructions[branch].flags=1;
        auto result=rewrite_lowir_known_branches(actual,Device::cpu);require(result);
        if(mode==3)require(result.rewritten==1 && actual.instructions[branch].ops[0]==lowir::Value::block(no));
        else require(result.rewritten==0 && result.skipped==1 && actual.instructions[branch].op==lowir::Opcode::Branch);
    }
}
void bounded_analysis_and_backend_failures_do_not_edit() {
    lowir::Program p;auto symbol=function(p);lowir::FunctionBuilder b(p,symbol);
    auto entry=b.add_block(name(p,"entry")),yes=b.add_block(name(p,"yes")),no=b.add_block(name(p,"no"));
    b.place_block(entry);b.place_block(yes);b.place_block(no);b.set_insertion_block(entry);
    const auto i32=lowir::Type::scalar(lowir::TypeKind::I32);
    auto seed=unary(b,lowir::Opcode::Const,i32,b.integer(1),"seed");
    auto condition=b.binary(lowir::BinaryOp::Add,i32,lowir::Value::temp(seed),b.integer(1),name(p,"condition"));
    b.branch(lowir::Value::temp(condition),yes,no);auto branch=b.last_instruction(entry);
    b.set_insertion_block(yes);b.ret(i32,b.integer(42));
    b.set_insertion_block(no);b.ret(i32,b.integer(0));b.finish();auto& actual=body(p,symbol);
    const auto original=actual.instructions[branch];
    auto limited=rewrite_lowir_known_branches(actual,Device::cpu,0,64);
    require(limited && limited.limit_reached && limited.rewritten==0 && limited.skipped==1);
    require(actual.instructions[branch].op==original.op && actual.instructions[branch].ops[0]==original.ops[0]);
    auto failed_cfg=rewrite_lowir_known_branches(actual,Device::cpu,64,0);
    require(!failed_cfg && failed_cfg.rewritten==0 && actual.instructions[branch].op==original.op);
#if !defined(CXC_GPU_CUDA)
    auto gpu=rewrite_lowir_known_branches(actual,Device::gpu);
    require(!gpu && gpu.rewritten==0 && actual.instructions[branch].op==original.op);
#endif
    auto automatic=rewrite_lowir_known_branches(actual,Device::automatic);
    require(automatic && automatic.rewritten==1);
    require(automatic.propagation_fallback==(automatic.propagation_used==Device::cpu));
    require(automatic.fallback==(automatic.used==Device::cpu));
}
void normal_program_stage_reports_real_changes() {
    lowir::Program p;auto symbol=function(p);lowir::FunctionBuilder b(p,symbol);
    auto entry=b.add_block(name(p,"entry")),yes=b.add_block(name(p,"yes")),no=b.add_block(name(p,"no"));
    b.place_block(entry);b.place_block(yes);b.place_block(no);b.set_insertion_block(entry);
    const auto i32=lowir::Type::scalar(lowir::TypeKind::I32);
    auto unused=b.binary(lowir::BinaryOp::Mul,i32,b.integer(6),b.integer(7),name(p,"unused"));
    auto condition=b.binary(lowir::BinaryOp::Add,i32,b.integer(20),b.integer(22),name(p,"condition"));
    b.branch(lowir::Value::temp(condition),yes,no);auto branch=b.last_instruction(entry);
    b.set_insertion_block(yes);b.ret(i32,b.integer(42));
    b.set_insertion_block(no);b.ret(i32,b.integer(0));b.finish();auto& actual=body(p,symbol);
    auto report=fold_native_program_literals(p,Device::cpu);
    require(report.error.empty() && report.functions==1 && report.rewritten==2);
    require(report.dead_values_removed==1 && report.known_branches_rewritten==1);
    require(report.cpu_batches>=4 && report.gpu_batches==0 && report.fallbacks==0);
    require(!placed(actual,entry,actual.temps[unused].def));
    require(actual.instructions[branch].op==lowir::Opcode::Jump);
}
}
int main() {
    constant_temp_condition_and_location();phi_edge_policy(true);phi_edge_policy(false);
    unknown_shared_target_and_flagged();bounded_analysis_and_backend_failures_do_not_edit();
    normal_program_stage_reports_real_changes();
}

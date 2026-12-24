// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_dead_value_rewrite.hpp"
#include "gpu_lowir_rewrite_fixture.hpp"
#include <array>
using namespace cxc::gpu_compile;
using namespace rewrite_test;
namespace {
void real_links_and_cross_block_use() {
    lowir::Program p;auto symbol=function(p,true);lowir::FunctionBuilder b(p,symbol);
    const auto entry=b.add_block(name(p,"entry")),exit=b.add_block(name(p,"exit"));
    b.place_block(entry);b.place_block(exit);b.set_insertion_block(entry);
    const auto i32=lowir::Type::scalar(lowir::TypeKind::I32);
    b.set_current_location({name(p,"dead.cpp"),12,3,0});
    const auto first=unary(b,lowir::Opcode::Const,i32,b.integer(7),"unused_first");
    const auto copy=unary(b,lowir::Opcode::Copy,i32,b.integer(8),"unused_copy");
    const auto live=b.binary(lowir::BinaryOp::Add,i32,lowir::Value::temp(b.parameter(0)),b.integer(1),name(p,"live"));
    const auto middle=b.binary(lowir::BinaryOp::Mul,i32,b.integer(6),b.integer(7),name(p,"unused_middle"));
    auto slot=b.add_slot(name(p,"slot"),i32);
    const auto address=unary(b,lowir::Opcode::Addr,p.pointer_type(),lowir::Value::slot(slot),"unused_address");
    b.jump(exit);auto jump=b.last_instruction(entry);
    b.set_insertion_block(exit);
    const auto tail=unary(b,lowir::Opcode::Const,i32,b.integer(9),"unused_exit");
    b.ret(i32,lowir::Value::temp(live));b.finish();
    auto& actual=body(p,symbol);
    auto live_id=actual.temps[live].def,ret=actual.blocks[exit].last;
    const auto count=actual.instructions.size(),temps=actual.temps.size();
    const auto location=actual.instructions[live_id].location;
    const auto layout=actual.layout;
    auto result=rewrite_lowir_dead_values(actual,Device::cpu);
    require(result && result.rewritten==5 && result.used==Device::cpu && !result.fallback);
    require(actual.blocks[entry].first==live_id && actual.instructions[live_id].next==jump);
    require(actual.blocks[entry].last==jump && actual.blocks[exit].first==ret);
    require(actual.instructions.size()==count && actual.temps.size()==temps && actual.layout==layout);
    require(actual.instructions[live_id].location==location && actual.instructions[ret].ops[0]==lowir::Value::temp(live));
    for(auto temp:{first,copy,middle,address,tail}) {
        auto id=actual.temps[temp].def;
        require(!placed(actual,entry,id) && !placed(actual,exit,id));
        require(actual.instructions[id].next==lowir::kNoId);
    }
}
void traps_flags_and_side_effects_stay() {
    lowir::Program p;auto symbol=function(p);lowir::FunctionBuilder b(p,symbol);
    auto entry=b.add_block(name(p,"entry"));b.place_block(entry);b.set_insertion_block(entry);
    const auto i32=lowir::Type::scalar(lowir::TypeKind::I32);
    auto slot=b.add_slot(name(p,"slot"),i32);
    auto flagged=unary(b,lowir::Opcode::Const,i32,b.integer(9),"flagged");
    auto divide=b.binary(lowir::BinaryOp::Div,i32,b.integer(1),b.integer(0),name(p,"divide"));
    auto shift=b.binary(lowir::BinaryOp::Shl,i32,b.integer(1),b.integer(32),name(p,"shift"));
    auto load=b.load(i32,lowir::Value::slot(slot),name(p,"load"));
    lowir::Signature signature{};signature.result=i32;
    auto callee=p.symbol_for(name(p,"external"));
    p.declare_function(callee,lowir::SymbolKind::FunctionDeclaration,p.add_signature(signature));
    auto call=b.call(i32,lowir::Value::symbol(callee),nullptr,0,lowir::kNoId,name(p,"effect"));
    b.store(i32,b.integer(42),lowir::Value::slot(slot));
    auto select=lowir::make_instruction(lowir::Opcode::Select,i32);
    select.ops[0]=b.integer(1);select.ops[1]=b.integer(2);select.ops[2]=b.integer(3);
    auto selected=b.append_value(select,i32,name(p,"selected"));
    const auto f32=lowir::Type::scalar(lowir::TypeKind::F32);
    const auto one=b.literal(lowir::ValueKind::Float,lowir::TypeKind::F32,{0x3f800000u,0});
    auto floating=b.binary(lowir::BinaryOp::Add,f32,one,one,name(p,"floating"));
    b.ret(i32,b.integer(42));b.finish();
    auto& actual=body(p,symbol);actual.instructions[actual.temps[flagged].def].flags=1;
    const auto original_first=actual.blocks[entry].first;
    auto result=rewrite_lowir_dead_values(actual,Device::cpu);
    require(result && result.rewritten==0 && result.skipped==7);
    require(actual.blocks[entry].first==original_first);
    for(auto temp:{flagged,divide,shift,load,call,selected,floating})require(placed(actual,entry,actual.temps[temp].def));
}
void one_snapshot_and_device_boundary() {
    lowir::Program p;auto symbol=function(p);lowir::FunctionBuilder b(p,symbol);
    auto entry=b.add_block(name(p,"entry"));b.place_block(entry);b.set_insertion_block(entry);
    const auto i32=lowir::Type::scalar(lowir::TypeKind::I32);
    auto producer=unary(b,lowir::Opcode::Const,i32,b.integer(7),"producer");
    auto consumer=unary(b,lowir::Opcode::Copy,i32,lowir::Value::temp(producer),"consumer");
    b.ret(i32,b.integer(42));b.finish();auto& actual=body(p,symbol);
#if !defined(CXC_GPU_CUDA)
    const auto before=actual.blocks[entry].first;
    auto gpu=rewrite_lowir_dead_values(actual,Device::gpu);
    require(!gpu && gpu.rewritten==0 && actual.blocks[entry].first==before);
#endif
    auto result=rewrite_lowir_dead_values(actual,Device::automatic);
    require(result && result.rewritten==1);
    require(placed(actual,entry,actual.temps[producer].def));
    require(!placed(actual,entry,actual.temps[consumer].def));
    require(result.fallback==(result.used==Device::cpu));
    auto second=rewrite_lowir_dead_values(actual,Device::cpu);
    require(second && second.rewritten==1 && !placed(actual,entry,actual.temps[producer].def));
}
}
int main() {real_links_and_cross_block_use();traps_flags_and_side_effects_stay();one_snapshot_and_device_boundary();}

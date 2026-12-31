// SPDX-License-Identifier: Apache-2.0
#include "native_strict_allocation_lifetime.hpp"
#include <cassert>

using namespace lowir;
using namespace cxc::gpu_compile;

namespace {
Instruction inst(Opcode op,Type type,InstId next=kNoId,TempId result=kNoId) {
    Instruction i{};i.op=op;i.type=type;i.next=next;i.result=result;
    for(auto& v:i.ops)v=Value::none();
    return i;
}
FunctionBody body() {
    FunctionBody b;
    const auto ptr=Type::pointer(8),i32=Type::scalar(TypeKind::I32),i64=Type::scalar(TypeKind::I64),v=Type::scalar(TypeKind::Void);
    b.literals={{33,0},{0,0},{1,0}};
    b.operands={Value::make(ValueKind::Integer,0),Value::temp(4)};
    b.slots.resize(1);b.slots[0].kind=SlotKind::Plain;b.slots[0].type=ptr;
    b.temps.resize(5);
    for(TempId t=0;t<5;++t){b.temps[t].kind=TempKind::Plain;b.temps[t].type=t==3?i64:ptr;}
    b.temps[0].def=0;b.temps[1].def=2;b.temps[2].def=3;b.temps[3].def=4;b.temps[4].def=8;
    b.blocks.resize(4);b.layout={0,1,2,3};
    b.blocks[0].first=0;b.blocks[0].last=5;
    b.blocks[1].first=b.blocks[1].last=6;
    b.blocks[2].first=b.blocks[2].last=7;
    b.blocks[3].first=8;b.blocks[3].last=10;
    b.instructions={
        inst(Opcode::Call,ptr,1,0),inst(Opcode::Store,ptr,2),
        inst(Opcode::Load,ptr,3,1),inst(Opcode::Copy,ptr,4,2),
        inst(Opcode::Compare,ptr,5,3),inst(Opcode::Branch,v),
        inst(Opcode::Return,i32),inst(Opcode::Jump,v),
        inst(Opcode::Load,ptr,9,4),inst(Opcode::Call,v,10),
        inst(Opcode::Return,i32)};
    auto& i=b.instructions;
    i[0].ops[0]=Value::symbol(11);i[0].extra_count=1;
    i[1].ops[0]=Value::temp(0);i[1].ops[1]=Value::slot(0);
    i[2].ops[0]=Value::slot(0);
    i[3].ops[0]=Value::make(ValueKind::Integer,1);
    i[4].ops[0]=Value::temp(1);i[4].ops[1]=Value::temp(2);
    i[4].sub=static_cast<std::uint8_t>(ComparePredicate::Eq);
    i[5].ops[0]=Value::temp(3);i[5].ops[1]=Value::block(1);i[5].ops[2]=Value::block(2);
    i[6].ops[0]=Value::make(ValueKind::Integer,1);
    i[7].ops[0]=Value::block(3);
    i[8].ops[0]=Value::slot(0);
    i[9].ops[0]=Value::symbol(12);i[9].extra_first=1;i[9].extra_count=1;
    i[10].ops[0]=Value::make(ValueKind::Integer,2);
    // Actual selected CP34 source LowIR typed lexical pointer accesses.
    i[1].flags=IF_TYPED;i[2].flags=IF_TYPED;i[8].flags=IF_TYPED;
    return b;
}
bool covered(const FunctionBody& b){return check_native_allocation_lifetime_body(b,11,12,0).covered();}
}
int main() {
    auto b=body();
    const auto yes=check_native_allocation_lifetime_body(b,11,12,0);
    assert(yes.covered()&&yes.extent==33&&yes.allocate==0&&yes.release==9&&yes.branch==5);
    assert(yes.cells==1&&yes.stores==1&&yes.loads==2&&yes.uses==5&&yes.exit_paths==2&&yes.work==19);
    // Mutation controls: check actual LowIR record identities rather than
    // constructing a synthetic success receipt from counters.
    b=body();b.literals[0].low=0;assert(!covered(b));
    b=body();b.literals[0].low=65;assert(!covered(b));
    b=body();b.instructions[1].ops[0]=Value::temp(1);assert(!covered(b));
    b=body();b.instructions[2].ops[0]=Value::temp(0);assert(!covered(b));
    b=body();b.instructions[3].ops[0]=Value::make(ValueKind::Integer,2);assert(!covered(b));
    b=body();b.instructions[4].ops[0]=Value::temp(0);assert(!covered(b));
    b=body();b.instructions[5].ops[1]=Value::block(2);assert(!covered(b));
    b=body();b.instructions[6]=b.instructions[9];assert(!covered(b));
    b=body();b.instructions[7]=inst(Opcode::Return,Type::scalar(TypeKind::I32));assert(!covered(b));
    b=body();b.instructions[8].ops[0]=Value::slot(1);assert(!covered(b));
    b=body();b.operands[1]=Value::temp(0);assert(!covered(b));
    b=body();b.instructions[9].ops[0]=Value::symbol(11);assert(!covered(b));
    b=body();b.instructions[10]=b.instructions[9];assert(!covered(b));
    b=body();b.instructions.push_back(inst(Opcode::Load,Type::pointer(8)));assert(!covered(b));
    b=body();b.slots.push_back(b.slots[0]);assert(!covered(b));
    b=body();b.instructions[1].flags=0;assert(!covered(b));
    b=body();b.instructions[2].flags=0;assert(!covered(b));
    b=body();b.instructions[8].flags=IF_TYPED|IF_VOLATILE;assert(!covered(b));
    b=body();b.instructions[1].flags=IF_TYPED|IF_VOLATILE;assert(!covered(b));
    b=body();b.instructions[3].op=Opcode::Const;assert(!covered(b));
    b=body();b.instructions[3].flags=IF_NONNULL;assert(!covered(b));
    b=body();b.instructions[3].ops[0]=Value::temp(0);assert(!covered(b));
}

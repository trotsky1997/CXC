#include "gpu_compile/lowir_pointer_origins.hpp"
#include <cassert>
using namespace lowir;
using namespace cxc::gpu_compile;

static void expect(const PointerOrigin& p, PointerOriginKind kind, uint32_t id)
{
    assert(p.kind==kind&&p.id==id);
}
int main()
{
    FunctionBody body;
    body.parameter_count=1;
    body.temps.resize(7);
    body.slots.resize(2);
    for(auto& slot:body.slots)slot.type=Type::scalar(TypeKind::I32);
    for(TempId t=0;t<7;++t){
        body.temps[t].kind=TempKind::Plain;body.temps[t].type=body.pointer_type();
        body.temps[t].def=t==0?kNoId:t-1;
    }
    body.literals.push_back({0,0});body.literals.push_back({1,0});
    auto emit=[&](Opcode op,TempId result,Value a,Value b,Value c){
        Instruction i{};i.op=op;i.result=result;i.next=result;i.type=body.pointer_type();
        i.order=MemoryOrder::Relaxed;i.ops[0]=a;i.ops[1]=b;i.ops[2]=c;
        body.instructions.push_back(i);
    };
    // Reverse actual insertion order of slot seeds; output origins use actual
    // provider's canonical key order, not a synthetic implementation.
    emit(Opcode::Addr,1,Value::slot(1),Value::none(),Value::none());
    emit(Opcode::Addr,2,Value::slot(0),Value::none(),Value::none());
    emit(Opcode::Addr,3,Value::symbol(7),Value::none(),Value::none());
    emit(Opcode::Const,4,Value::make(ValueKind::Integer,0),Value::none(),Value::none());
    emit(Opcode::Select,5,Value::make(ValueKind::Integer,1),Value::temp(1),Value::temp(2));
    emit(Opcode::Select,6,Value::make(ValueKind::Integer,1),Value::temp(3),Value::temp(4));
    body.instructions.back().next=kNoId;
    body.blocks.push_back({0,0,5,BlockKind::Plain});body.layout={0};
    const auto result=analyze_lowir_pointer_origins(body,Device::cpu,16);
    assert(result&&result.used==Device::cpu&&result.value.rows.size()==7);
    assert(result.value.rounds==3);
    const auto& rows=result.value.rows;
    for(TempId t=0;t<7;++t)assert(rows[t].temp==t);
    assert(rows[0].unknown&&rows[0].origins.empty());
    for(TempId t=1;t<5;++t)assert(!rows[t].unknown&&rows[t].origins.size()==1);
    expect(rows[1].origins[0],PointerOriginKind::slot,1);
    expect(rows[2].origins[0],PointerOriginKind::slot,0);
    expect(rows[3].origins[0],PointerOriginKind::global,7);
    expect(rows[4].origins[0],PointerOriginKind::nullable,kNoId);
    assert(!rows[5].unknown&&rows[5].origins.size()==2);
    expect(rows[5].origins[0],PointerOriginKind::slot,0);
    expect(rows[5].origins[1],PointerOriginKind::slot,1);
    assert(!rows[6].unknown&&rows[6].origins.size()==2);
    expect(rows[6].origins[0],PointerOriginKind::global,7);
    expect(rows[6].origins[1],PointerOriginKind::nullable,kNoId);
    const auto capped=analyze_lowir_pointer_origins(body,Device::cpu,1);
    assert(!capped&&capped.error=="flow did not converge within maximum rounds"&&capped.value.rows.empty());
    body.parameter_count=8;
    const auto invalid=analyze_lowir_pointer_origins(body,Device::cpu,16);
    assert(!invalid&&invalid.error=="LowIR parameter count exceeds temporary table");
    return 0;
}

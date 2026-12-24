#include "lowir_local_facts.hpp"
#include "lowir_pointer_nullness.hpp"
#include <cassert>
using namespace cxc::gpu_compile;
int main() {
    using namespace lowir;
    Program program{}; FunctionBody body;
    Slot local{}; local.type=Type::object(16,3); body.slots.push_back(local);
    body.temps.push_back({0,body.pointer_type(),0,TempKind::Plain});
    Instruction address{};address.op=Opcode::Addr;address.ops[0]=Value::slot(0);
    address.result=0;address.next=1;
    Instruction load{};load.op=Opcode::Load;load.ops[0]=Value::temp(0);
    load.type=Type::scalar(TypeKind::I64);load.result=kNoId;load.next=2;
    Instruction ret{};ret.op=Opcode::Return;ret.ops[0]=Value::temp(0);
    ret.result=kNoId;ret.next=kNoId;
    body.instructions={address,load,ret};body.blocks.push_back({0,0,2,BlockKind::Plain});body.layout={0};
    LowirPointerOrigins origins;LowirPointerOriginRow origin;origin.temp=0;
    origin.origins.push_back({PointerOriginKind::slot,0});origins.rows.push_back(origin);
    const auto facts=collect_local_instruction_facts(program,body,origins);
    assert(facts.accesses.size()==1 && facts.accesses[0].access_width_bytes==8);
    assert(facts.return_escapes.size()==1 && facts.return_escapes[0].slot==0);
    const auto ranges=analyze_lowir_memory_access_ranges(origins,{},facts.accesses);
    assert(ranges.size()==1 && ranges[0].status==LowirMemoryRangeStatus::within_slot);
    const auto nullness=analyze_lowir_pointer_nullness(body,Device::cpu,4);
    assert(nullness && nullness.value.rows[0].state==PointerNullness::definitely_nonnull);
    assert(nullness.value.dereferences.size()==1);
}

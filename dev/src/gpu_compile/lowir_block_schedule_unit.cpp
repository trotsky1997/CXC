#include "lowir_block_schedule.hpp"
#include <cassert>
using namespace cxc::gpu_compile;
int main(){
    lowir::FunctionBody body;
    lowir::Instruction a{},b{},c{};
    a.op=b.op=lowir::Opcode::Const;c.op=lowir::Opcode::Store;
    a.next=1;b.next=2;c.next=lowir::kNoId;
    body.instructions={a,b,c};body.layout={0};body.blocks.push_back({0,0,2,lowir::BlockKind::Plain});
    auto result=lowir_block_schedule(body);assert(result);
    assert(result.blocks[0].batches.size()==2&&result.blocks[0].batches[0].instructions.size()==2);
    assert(result.blocks[0].batches[1].barrier);
    // Real placed instruction and definition records exercise equal and lower
    // candidate stage comparisons as well as barriers and last-boundary stop.
    lowir::FunctionBody rich;
    using lowir::Opcode;
    rich.instructions.resize(11);rich.temps.resize(10);
    rich.layout={0};rich.blocks.push_back({0,0,9,lowir::BlockKind::Plain});
    for(lowir::InstId id=0;id<11;++id) {
        lowir::Instruction inst{};inst.op=Opcode::Const;inst.next=id+1;
        inst.result=id<10?id:lowir::kNoId;inst.type=lowir::Type::scalar(lowir::TypeKind::I32);
        inst.order=lowir::MemoryOrder::Relaxed;
        inst.ops[0]=inst.ops[1]=inst.ops[2]=lowir::Value::none();
        rich.instructions[id]=inst;
        if(id<10) {
            rich.temps[id].def=id;rich.temps[id].type=inst.type;
            rich.temps[id].kind=lowir::TempKind::Plain;
        }
    }
    rich.instructions[2].op=Opcode::Binary;
    rich.instructions[2].ops[0]=lowir::Value::temp(0);rich.instructions[2].ops[1]=lowir::Value::temp(1);
    rich.instructions[3].op=Opcode::Binary;
    rich.instructions[3].ops[0]=lowir::Value::temp(2);rich.instructions[3].ops[1]=lowir::Value::temp(0);
    rich.instructions[4].op=Opcode::Store;rich.instructions[4].result=lowir::kNoId;rich.temps[4].def=lowir::kNoId;
    rich.instructions[6].op=Opcode::Unary;rich.instructions[6].ops[0]=lowir::Value::temp(5);
    rich.instructions[7].op=Opcode::Binary;rich.instructions[7].flags=lowir::IF_NO_WRAP;
    rich.instructions[7].ops[0]=lowir::Value::temp(5);rich.instructions[7].ops[1]=lowir::Value::temp(6);
    rich.instructions[8].op=Opcode::Select;rich.instructions[8].extra_count=1;rich.instructions[8].extra_first=0;
    rich.operands.push_back(lowir::Value::temp(6));
    const auto planned=lowir_block_schedule(rich);
    assert(planned&&planned.blocks.size()==1&&planned.blocks[0].block==0);
    const auto& batches=planned.blocks[0].batches;
    assert(batches.size()==9);
    assert(batches[0].instructions.size()==2&&batches[0].instructions[0]==0&&batches[0].instructions[1]==1&&!batches[0].barrier);
    for(size_t i=1;i<9;++i) {
        assert(batches[i].instructions.size()==1&&batches[i].instructions[0]==i+1);
        assert(batches[i].barrier==(i==3||i==6||i==7));
    }
    lowir::FunctionBody empty;const auto empty_plan=lowir_block_schedule(empty);
    assert(empty_plan&&empty_plan.blocks.empty());
    rich.layout={1};const auto invalid_block=lowir_block_schedule(rich);
    assert(!invalid_block&&invalid_block.error=="invalid block identity");
    rich.layout={0,0};const auto duplicate=lowir_block_schedule(rich);
    assert(!duplicate&&duplicate.error=="invalid instruction chain");
    rich.layout={0};rich.blocks[0].last=lowir::kNoId;rich.instructions[9].next=5;
    const auto cycle=lowir_block_schedule(rich);assert(!cycle&&cycle.error=="invalid instruction chain");
    rich.instructions[9].next=100;
    const auto invalid_next=lowir_block_schedule(rich);assert(!invalid_next&&invalid_next.error=="invalid instruction chain");
    return 0;
}

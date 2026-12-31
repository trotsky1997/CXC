#include "gpu_compile/lowir_memory_copy_facts.hpp"
#include <cassert>
int main(){
    using namespace lowir;using namespace cxc::gpu_compile;
    FunctionBody body;
    // Real instruction record, with the same fields initialized by the
    // Builder factory; this unit exercises memory-copy facts, not Builder.
    Instruction inst{};
    inst.op=Opcode::CopyObject;inst.sub=0;inst.flags=0;inst.order=MemoryOrder::Relaxed;
    inst.result=kNoId;inst.next=kNoId;inst.type=Type::scalar(TypeKind::Void);
    inst.ops[0]=inst.ops[1]=inst.ops[2]=Value::none();
    inst.extra_first=0;inst.extra_count=0;inst.immediate=0;inst.location=0;
    inst.ops[0]=Value::make(ValueKind::Slot,0);inst.ops[1]=Value::make(ValueKind::Slot,1);inst.immediate=32;
    body.instructions.push_back(inst);
    auto result=lowir_memory_copy_facts(body,{});
    assert(result.size()==1&&result[0].bytes==32&&result[0].overlap==CopyOverlap::disjoint);
}

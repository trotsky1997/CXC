#include "gpu_compile/lowir_memory_copy_facts.hpp"
#include <cassert>
int main(){
    using namespace lowir;using namespace cxc::gpu_compile;
    FunctionBody body;auto inst=make_instruction(Opcode::CopyObject,Type::scalar(TypeKind::Void));
    inst.ops[0]=Value::make(ValueKind::Slot,0);inst.ops[1]=Value::make(ValueKind::Slot,1);inst.immediate=32;
    body.instructions.push_back(inst);
    auto result=lowir_memory_copy_facts(body,{});
    assert(result.size()==1&&result[0].bytes==32&&result[0].overlap==CopyOverlap::disjoint);
}

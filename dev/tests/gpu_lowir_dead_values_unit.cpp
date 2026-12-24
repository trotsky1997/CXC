#include "gpu_compile/lowir_dead_values.hpp"
#include <cassert>
int main(){
    using namespace lowir;using namespace cxc::gpu_compile;
    FunctionBody body;body.temps.resize(2);
    auto a=make_instruction(Opcode::Const,Type::scalar(TypeKind::I32));a.result=0;
    auto b=make_instruction(Opcode::Load,Type::scalar(TypeKind::I32));b.result=1;
    body.instructions={a,b};
    LowirUseDef input;input.instruction_ids={0,1};
    auto result=lowir_unused_pure_values(body,input);
    assert(result.size()==1&&result[0].result==0);
}

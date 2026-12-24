#include "gpu_compile/lowir_value_interval.hpp"
#include <cassert>
int main(){
    lowir::FunctionBody body;
    const auto type=lowir::Type::scalar(lowir::TypeKind::I32);
    body.temps.resize(1);body.temps[0].type=type;
    body.literals={{4,0},{9,0}};
    auto inst=lowir::make_instruction(lowir::Opcode::Binary,type);
    inst.sub=static_cast<std::uint8_t>(lowir::BinaryOp::Add);
    inst.ops[0]=lowir::Value::make(lowir::ValueKind::Integer,0);
    inst.ops[1]=lowir::Value::make(lowir::ValueKind::Integer,1);
    inst.result=0;body.instructions.push_back(inst);
    auto facts=cxc::gpu_compile::lowir_value_intervals(body,{});
    assert(facts.temps[0].known&&facts.temps[0].minimum==13&&facts.temps[0].maximum==13);
}

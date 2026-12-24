#include "lowir_dead_values.hpp"
namespace cxc::gpu_compile {
namespace {
bool pure(const lowir::Instruction& inst){
    using O=lowir::Opcode;using B=lowir::BinaryOp;
    if(inst.op==O::Const||inst.op==O::Copy||inst.op==O::Addr||inst.op==O::Phi||inst.op==O::Select)return true;
    if(inst.op==O::Binary&&inst.type.is_integer()){
        auto op=static_cast<B>(inst.sub);
        return op==B::Add||op==B::Sub||op==B::Mul||op==B::And||op==B::Or||op==B::Xor;
    }
    return false;
}
}
std::vector<LowirUnusedPureValue> lowir_unused_pure_values(const lowir::FunctionBody& body,const LowirUseDef& lowered){
    std::vector<bool> used(body.temps.size());
    for(auto id:lowered.input.operands)if(id<used.size())used[id]=true;
    std::vector<LowirUnusedPureValue> result;
    for(auto id:lowered.instruction_ids)if(id<body.instructions.size()){
        const auto& inst=body.instructions[id];
        if(inst.result<used.size()&&!used[inst.result]&&pure(inst))result.push_back({id,inst.result});
    }
    return result;
}
}

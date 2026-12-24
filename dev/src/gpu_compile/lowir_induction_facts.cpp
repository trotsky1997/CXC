#include "lowir_induction_facts.hpp"
#include <algorithm>
#include <limits>
namespace cxc { namespace gpu_compile {
std::vector<LowirInductionFact> lowir_induction_facts(const lowir::FunctionBody& body,
const LowirCfg& cfg,const LowirLoopForest& forest){
    std::vector<LowirInductionFact> result;
    for(const auto& loop:forest.loops){
        if(loop.header>=cfg.block_ids.size()||loop.latches.size()!=1||loop.latches[0]>=cfg.block_ids.size())continue;
        const auto header=cfg.block_ids[loop.header],latch=cfg.block_ids[loop.latches[0]];
        if(header>=body.blocks.size())continue;
        std::vector<lowir::BlockId> members;
        for(auto dense:loop.members)if(dense<cfg.block_ids.size())members.push_back(cfg.block_ids[dense]);
        auto instruction=body.blocks[header].first;
        while(instruction!=lowir::kNoId&&instruction<body.instructions.size()){
            const auto& phi=body.instructions[instruction];
            if(phi.op!=lowir::Opcode::Phi)break;
            if(phi.result<body.temps.size()&&phi.type.is_integer()&&phi.extra_count==4&&
               phi.extra_first<=body.operands.size()&&phi.extra_count<=body.operands.size()-phi.extra_first){
                lowir::Value initial=lowir::Value::none(),update=lowir::Value::none();
                for(std::size_t i=0;i<4;i+=2){
                    auto block=body.operands[phi.extra_first+i],value=body.operands[phi.extra_first+i+1];
                    if(!block.is(lowir::ValueKind::Block))continue;
                    if(block.index==latch)update=value;
                    else if(std::find(members.begin(),members.end(),block.index)==members.end())initial=value;
                }
                using lowir::ValueKind;using lowir::Opcode;using lowir::BinaryOp;
                if(!initial.is(ValueKind::None)&&update.is(ValueKind::Temp)&&update.index<body.temps.size()){
                    const auto def=body.temps[update.index].def;
                    if(def<body.instructions.size()){
                        const auto& step=body.instructions[def];
                        if(step.op==Opcode::Binary&&step.ops[0].is(ValueKind::Temp)&&step.ops[0].index==phi.result&&
                           step.ops[1].is(ValueKind::Integer)&&step.ops[1].index<body.literals.size()){
                            const auto literal=body.literals[step.ops[1].index];
                            auto op=static_cast<BinaryOp>(step.sub);
                            auto stride=static_cast<std::int64_t>(literal.low);
                            if((literal.high==0||literal.high==UINT64_MAX)&&(op==BinaryOp::Add||op==BinaryOp::Sub)&&
                               !(op==BinaryOp::Sub&&stride==INT64_MIN)){
                                if(op==BinaryOp::Sub)stride=-stride;
                                result.push_back({header,latch,phi.result,update.index,initial,stride});
                            }
                        }
                    }
                }
            }
            if(instruction==body.blocks[header].last)break;
            if(phi.next==instruction)break;instruction=phi.next;
        }
    }
    return result;
}
} }

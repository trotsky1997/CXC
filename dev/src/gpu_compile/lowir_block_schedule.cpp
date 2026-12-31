#include "lowir_block_schedule.hpp"
#include <algorithm>
#include <map>
namespace cxc { namespace gpu_compile {
namespace {
bool independent_candidate(const lowir::Instruction& inst) {
    using lowir::Opcode;
    switch(inst.op) {
    case Opcode::Const:case Opcode::Copy:case Opcode::Addr:case Opcode::Index:
    case Opcode::Unary:case Opcode::Binary:case Opcode::Compare:case Opcode::Select:
        return inst.flags==0;
    default:return false;
    }
}
}
LowirScheduleResult lowir_block_schedule(const lowir::FunctionBody& body){
    LowirScheduleResult result;
    std::vector<bool> seen(body.instructions.size());
    for(auto block:body.layout){
        if(block>=body.blocks.size()){result.error="invalid block identity";return result;}
        LowirBlockSchedule schedule;schedule.block=block;
        std::vector<lowir::InstId> ids;
        std::map<lowir::InstId,std::size_t> stages;
        auto id=body.blocks[block].first;
        while(id!=lowir::kNoId){
            if(id>=body.instructions.size()||seen[id]){result.error="invalid instruction chain";return result;}
            seen[id]=true;ids.push_back(id);if(id==body.blocks[block].last)break;id=body.instructions[id].next;
        }
        std::size_t first=0;
        for(auto instruction:ids){
            const auto& inst=body.instructions[instruction];
            bool barrier=!independent_candidate(inst);
            auto level=first;
            if(!barrier){
                for(auto operand:inst.ops)if(operand.is(lowir::ValueKind::Temp)&&operand.index<body.temps.size()){
                    const auto def=body.temps[operand.index].def;
                    if(auto found=stages.find(def);found!=stages.end()) {
                        const auto required=found->second+1;
                        if(required>level)level=required;
                    }
                }
                if(inst.extra_count)barrier=true;
            }
            if(barrier){level=schedule.batches.size();first=level+1;}
            if(schedule.batches.size()<=level)schedule.batches.resize(level+1);
            schedule.batches[level].instructions.push_back(instruction);
            schedule.batches[level].barrier=barrier;stages.emplace(instruction,level);
        }
        result.blocks.push_back(std::move(schedule));
    }
    return result;
}
} }

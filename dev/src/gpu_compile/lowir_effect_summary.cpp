#include "lowir_effect_summary.hpp"
namespace cxc { namespace gpu_compile {
LowirEffectSummary lowir_effect_summary(const lowir::FunctionBody& body,const LocalInstructionFacts& facts){
    LowirEffectSummary result;
    for(const auto& access:facts.accesses){
        if(access.access==PointerAccessKind::load){
            if(access.known_slot_base)++result.local_reads;else ++result.unknown_reads;
        } else {if(access.known_slot_base)++result.local_writes;else ++result.unknown_writes;}
    }
    for(const auto& effect:facts.calls){
        ++result.calls;if(!effect.boundary_known)++result.unknown_calls;
        if(effect.may_read)++result.unknown_reads;if(effect.may_write)++result.unknown_writes;
        if(effect.may_unwind)++result.may_unwind_calls;
    }
    std::vector<bool> seen(body.instructions.size());
    using lowir::Opcode;
    for(auto block:body.layout)if(block<body.blocks.size()){
        auto id=body.blocks[block].first;
        while(id!=lowir::kNoId&&id<body.instructions.size()&&!seen[id]){
            seen[id]=true;const auto& inst=body.instructions[id];
            switch(inst.op){
            case Opcode::AtomicLoad:++result.atomic_operations;++result.unknown_reads;break;
            case Opcode::AtomicStore:++result.atomic_operations;++result.unknown_writes;break;
            case Opcode::AtomicExchange:case Opcode::AtomicAddFetch:case Opcode::AtomicCompareExchange:
                ++result.atomic_operations;++result.unknown_reads;++result.unknown_writes;break;
            case Opcode::ZeroInit:++result.unknown_writes;break;
            case Opcode::CopyObject:case Opcode::Asm:++result.unknown_reads;++result.unknown_writes;break;
            default:break;
            }
            if(id==body.blocks[block].last)break;id=inst.next;
        }
    }
    return result;
}
} }

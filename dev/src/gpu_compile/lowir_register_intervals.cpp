#include "lowir_register_intervals.hpp"
#include "lowir_use_def.hpp"
#include <algorithm>
#include <limits>

namespace cxc::gpu_compile {
Outcome<LowirRegisterIntervals> register_intervals(const lowir::FunctionBody& body,
                                                  const LowirLiveness& liveness) {
    Outcome<LowirRegisterIntervals> result;
    result.used=Device::cpu;
    auto uses=lower_use_def(body);
    if(!uses){result.error=uses.error;return result;}
    const auto& mapping=uses.value;
    if(liveness.block_ids.size()!=body.layout.size() || liveness.live_in.size()!=body.layout.size() ||
       liveness.live_out.size()!=body.layout.size()) {result.error="liveness block rows do not match";return result;}
    if(mapping.instruction_ids.size()>=UINT32_MAX) {result.error="interval position limit";return result;}
    auto& intervals=result.value.intervals;
    intervals.reserve(body.temps.size());
    for(std::size_t i=0;i<body.temps.size();++i){
        const auto type=body.temps[i].type;
        const auto k=type.kind();
        RegisterClass cls=RegisterClass::unsupported;
        if(k==lowir::TypeKind::F32||k==lowir::TypeKind::F64)cls=RegisterClass::floating;
        else if(k==lowir::TypeKind::I32||k==lowir::TypeKind::U32||k==lowir::TypeKind::I64||type.is_pointer())
            cls=RegisterClass::integer;
        const bool param=i<body.parameter_count;
        intervals.push_back({static_cast<lowir::TempId>(i),cls,param?0u:UINT32_MAX,0,false,param});
    }
    auto mark=[&](std::uint32_t value,std::uint32_t ordinal,bool across){
        if(value>=intervals.size())return false;
        auto& interval=intervals[value];
        interval.first=std::min(interval.first,ordinal);
        interval.last=std::max(interval.last,ordinal);
        interval.crosses_block|=across;
        return true;
    };
    std::vector<std::uint32_t> positions(body.instructions.size(),UINT32_MAX);
    for(std::size_t i=0;i<mapping.instruction_ids.size();++i) {
        const auto ordinal=static_cast<std::uint32_t>(i+1);
        const auto id=mapping.instruction_ids[i];
        positions[id]=ordinal;
        const auto definition=mapping.input.definitions[i];
        if(definition!=use_def_unresolved && !mark(definition,ordinal,false)) {
            result.error="interval has unknown definition";return result;
        }
        if(body.instructions[id].op==lowir::Opcode::Phi)continue; // PHI operands are live on predecessor exits.
        for(auto at=mapping.input.operand_offsets[i];at<mapping.input.operand_offsets[i+1];++at)
            if(!mark(mapping.input.operands[at],ordinal,false)){
                result.error="interval has unknown operand";return result;
            }
    }
    for(std::size_t b=0;b<body.layout.size();++b) {
        if(liveness.block_ids[b]!=body.layout[b]){result.error="liveness block ordering differs";return result;}
        const auto& block=body.blocks[body.layout[b]];
        if(block.first>=positions.size()||block.last>=positions.size()||
           positions[block.first]==UINT32_MAX||positions[block.last]==UINT32_MAX) {
            result.error="interval block has no mapped positions";return result;
        }
        for(auto value:liveness.live_in[b])if(!mark(value,positions[block.first],true)){
            result.error="unknown live-in temporary";return result;
        }
        for(auto value:liveness.live_out[b])if(!mark(value,positions[block.last],true)){
            result.error="unknown live-out temporary";return result;
        }
    }
    intervals.erase(std::remove_if(intervals.begin(),intervals.end(),
        [](const auto& interval){return interval.first==UINT32_MAX;}),intervals.end());
    std::stable_sort(intervals.begin(),intervals.end(),[](const auto& a,const auto& b){
        return a.first<b.first || (a.first==b.first && a.value<b.value);
    });
    return result;
}
}


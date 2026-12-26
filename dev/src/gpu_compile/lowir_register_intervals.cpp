#include "lowir_register_intervals.hpp"
#include "lowir_use_def.hpp"
#include <algorithm>
#include <limits>

namespace cxc::gpu_compile {
namespace {
bool interval_before(const RegisterInterval& a,const RegisterInterval& b) {
    return a.first<b.first || (a.first==b.first && a.value<b.value);
}

// The interval owner constructs exactly one record per TempId. Sentinel
// compaction preserves those unique values; the (first,value) order has
// no equivalent keys, so the prior stable order is reproduced exactly.
// This local heap uses no scratch allocation. root<end/2 bounds 2*root+1.
void sift_intervals(std::vector<RegisterInterval>& values,std::size_t root,std::size_t end) {
    while(root<end/2) {
        std::size_t child=root*2+1;
        if(child+1<end && interval_before(values[child],values[child+1])) ++child;
        if(!interval_before(values[root],values[child])) break;
        const RegisterInterval saved=values[root];
        values[root]=values[child];values[child]=saved;
        root=child;
    }
}
void order_intervals(std::vector<RegisterInterval>& values) {
    const std::size_t n=values.size();
    for(std::size_t root=n/2;root!=0;) sift_intervals(values,--root,n);
    for(std::size_t end=n;end>1;) {
        --end;
        const RegisterInterval saved=values[0];
        values[0]=values[end];values[end]=saved;
        sift_intervals(values,0,end);
    }
}
} // namespace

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
        if(ordinal<interval.first) interval.first=ordinal;
        if(ordinal>interval.last) interval.last=ordinal;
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
    std::size_t kept=0;
    for(std::size_t i=0;i<intervals.size();++i) {
        if(intervals[i].first==UINT32_MAX) continue;
        if(kept!=i) intervals[kept]=intervals[i];
        ++kept;
    }
    intervals.resize(kept);
    order_intervals(intervals);
    return result;
}
}


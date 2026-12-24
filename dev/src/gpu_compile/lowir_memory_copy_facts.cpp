#include "lowir_memory_copy_facts.hpp"
#include <optional>
namespace cxc::gpu_compile {
namespace {
std::optional<PointerOrigin> exclusive(lowir::Value value,const LowirPointerOrigins& origins){
    using V=lowir::ValueKind;
    if(value.is(V::Slot))return PointerOrigin{PointerOriginKind::slot,value.index};
    if(value.is(V::Symbol))return PointerOrigin{PointerOriginKind::global,value.index};
    if(value.is(V::Temp))for(const auto& row:origins.rows)
        if(row.temp==value.index&&!row.unknown&&row.origins.size()==1&&row.origins[0].kind!=PointerOriginKind::nullable)
            return row.origins[0];
    return std::nullopt;
}
}
std::vector<LowirMemoryCopyFact> lowir_memory_copy_facts(const lowir::FunctionBody& body,const LowirPointerOrigins& origins){
    std::vector<LowirMemoryCopyFact> out;
    for(lowir::InstId id=0;id<body.instructions.size();++id){
        const auto& inst=body.instructions[id];
        const bool zero=inst.op==lowir::Opcode::ZeroInit;
        if(!zero&&inst.op!=lowir::Opcode::CopyObject)continue;
        LowirMemoryCopyFact row;row.instruction=id;row.zero_init=zero;
        row.destination=inst.ops[zero?0:1];if(!zero)row.source=inst.ops[0];
        if(inst.immediate>=0){row.extent_known=true;row.bytes=static_cast<std::uint64_t>(inst.immediate);}
        if(!zero){
            const auto a=exclusive(row.source,origins),b=exclusive(row.destination,origins);
            if(row.source.kind==row.destination.kind&&row.source.index==row.destination.index)
                row.overlap=CopyOverlap::identical;
            else if(a&&b&&(a->kind!=b->kind||a->id!=b->id))row.overlap=CopyOverlap::disjoint;
        }
        out.push_back(row);
    }
    return out;
}
}

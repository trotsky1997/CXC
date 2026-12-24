#include "gpu_compile/lowir_pointer_nullness.hpp"
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {
using lowir::Opcode;
using lowir::ValueKind;
bool is_pointer_temp(const lowir::FunctionBody& body, lowir::TempId id) {
    return id < body.temps.size() && body.temps[id].type.is_pointer();
}
PointerNullness get(const lowir::FunctionBody& body, const std::vector<PointerNullness>& states, lowir::Value value) {
    if (value.is(ValueKind::Temp) && is_pointer_temp(body,value.index)) return states[value.index];
    if (value.is(ValueKind::Integer) && value.index < body.literals.size()) {
        const auto literal = body.literals[value.index];
        if (literal.low == 0 && literal.high == 0) return PointerNullness::definitely_null;
    }
    return PointerNullness::unknown;
}
PointerNullness meet(PointerNullness a, PointerNullness b) {
    return a == b ? a : PointerNullness::unknown;
}
PointerNullness infer(const lowir::FunctionBody& body,const lowir::Instruction& inst,
                      const std::vector<PointerNullness>& states) {
    auto value = [&](lowir::Value v) { return get(body,states,v); };
    switch (inst.op) {
    case Opcode::Addr:
        if (inst.ops[0].is(ValueKind::Slot) && inst.ops[0].index < body.slots.size())
            return PointerNullness::definitely_nonnull;
        break;
    case Opcode::Copy: case Opcode::Const:
        return value(inst.ops[0]);
    case Opcode::Select:
        return meet(value(inst.ops[1]),value(inst.ops[2]));
    case Opcode::Phi: {
        if (!inst.extra_count || inst.extra_count % 2 || inst.extra_first > body.operands.size() ||
            inst.extra_count > body.operands.size() - inst.extra_first) break;
        auto state = value(body.operands[inst.extra_first+1]);
        for (std::uint32_t i=3; i<inst.extra_count; i+=2)
            state = meet(state,value(body.operands[inst.extra_first+i]));
        return state;
    }
    default: break;
    }
    return PointerNullness::unknown;
}
}
Outcome<LowirPointerNullness> analyze_lowir_pointer_nullness(const lowir::FunctionBody& body,
        Device device,std::uint32_t max_rounds) {
    Outcome<LowirPointerNullness> out;
    out.used=Device::cpu;
    out.value.used=Device::cpu;
    if (device == Device::gpu) { out.error="unsupported: pointer nullness is a CPU stage"; return out; }
    if (!max_rounds) { out.error="pointer nullness requires a positive round count"; return out; }
    std::vector<PointerNullness> states(body.temps.size(),PointerNullness::unknown);
    std::vector<lowir::InstId> active;
    std::vector<bool> seen(body.instructions.size());
    for (auto block:body.layout) {
        if (block>=body.blocks.size()) continue;
        auto id=body.blocks[block].first;
        while(id!=lowir::kNoId && id<body.instructions.size() && !seen[id]) {
            seen[id]=true; active.push_back(id);
            if(id==body.blocks[block].last) break;
            id=body.instructions[id].next;
        }
    }
    for (std::uint32_t round=0; round<max_rounds; ++round) {
        bool changed=false;
        for (auto id:active) {
            const auto& inst=body.instructions[id];
            if (!is_pointer_temp(body,inst.result)) continue;
            const auto next=infer(body,inst,states);
            if (next!=states[inst.result]) { states[inst.result]=next; changed=true; }
        }
        out.value.rounds=round+1;
        if(!changed) break;
    }
    for (std::size_t i=0;i<body.temps.size();++i)
        if(is_pointer_temp(body,static_cast<lowir::TempId>(i)))
            out.value.rows.push_back({static_cast<lowir::TempId>(i),states[i]});
    for(auto id:active) {
        const auto& inst=body.instructions[id];
        if (inst.op!=Opcode::Load && inst.op!=Opcode::Store) continue;
        const auto address=inst.ops[inst.op==Opcode::Load?0:1];
        const auto state=get(body,states,address);
        if(state!=PointerNullness::unknown)
            out.value.dereferences.push_back({id,address.is(ValueKind::Temp)?address.index:lowir::kNoId,
                body.location_of(inst),state});
    }
    return out;
}
} }

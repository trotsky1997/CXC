// SPDX-License-Identifier: Apache-2.0
#include "lowir_dead_value_rewrite.hpp"
#include "opt/function_ir.h"
#include <utility>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {
bool removable(const lowir::FunctionBody& body, lowir::InstId id) {
    const auto& inst=body.instructions[id];
    if(inst.flags || inst.result==lowir::kNoId || inst.result<body.parameter_count ||
        inst.result>=body.temps.size() || body.temps[inst.result].def!=id)
        return false;
    using O=lowir::Opcode;
    switch(inst.op) {
    case O::Const: case O::Copy: case O::Addr:
        return true;
    case O::Binary:
        if(!inst.type.is_integer())return false;
        switch(static_cast<lowir::BinaryOp>(inst.sub)) {
        case lowir::BinaryOp::Add: case lowir::BinaryOp::Sub: case lowir::BinaryOp::Mul:
        case lowir::BinaryOp::And: case lowir::BinaryOp::Or: case lowir::BinaryOp::Xor:
            return true;
        default: return false;
        }
    default: return false;
    }
}
}

LowirDeadValueRewriteResult rewrite_lowir_dead_values(lowir::FunctionBody& body, Device requested) {
    LowirDeadValueRewriteResult out;
    auto lowered=lower_use_def(body);
    if(!lowered) {out.error=std::move(lowered.error);return out;}
    auto indexed=build_use_def(lowered.value.input,lowered.value.value_count,requested);
    out.used=indexed.used;
    out.fallback=requested==Device::automatic && indexed.used==Device::cpu;
    if(!indexed) {out.error=std::move(indexed.error);return out;}
    const auto& ids=lowered.value.instruction_ids;
    const auto& offsets=indexed.value.use_offsets;
    if(offsets.size()!=ids.size()+1) {
        out.error="dead-value use offsets do not match the placed instructions";
        return out;
    }
    // Stage the entire selection before unlinking. The indices here refer to
    // defining instruction positions, not TempIds or original InstIds.
    std::vector<unsigned char> remove(body.instructions.size(),0);
    for(std::size_t i=0;i<ids.size();++i) {
        const auto id=ids[i];
        const auto& inst=body.instructions[id];
        if(inst.result==lowir::kNoId || offsets[i]!=offsets[i+1])continue;
        if(removable(body,id))remove[id]=1;
        else ++out.skipped;
    }
    for(auto block:body.layout) {
        auto previous=lowir::kNoId;
        auto id=body.blocks[block].first;
        while(id!=lowir::kNoId) {
            const auto next=body.instructions[id].next;
            const bool last=id==body.blocks[block].last;
            if(remove[id]) {
                opt::unlink_after(body,block,previous,id);
                ++out.rewritten;
            } else previous=id;
            if(last)break;
            id=next;
        }
    }
    return out;
}
} }

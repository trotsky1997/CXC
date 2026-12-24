// SPDX-License-Identifier: Apache-2.0
#include "lowir_known_branch_rewrite.hpp"
#include <algorithm>
#include <limits>
#include <utility>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {
struct PhiEdit {
    lowir::InstId instruction;
    std::vector<lowir::Value> inputs;
};
struct BranchEdit {
    lowir::InstId instruction;
    lowir::BlockId taken;
};

// Plan all Phi changes for an edge together. A rejected edge must not change
// any previously planned inputs, including when several edges enter a block.
bool plan_phi_removal(const lowir::FunctionBody& body,
    const LowirFeasibleCfgResult& cfg, lowir::BlockId from, lowir::BlockId to,
    const std::vector<lowir::InstId>& phis, std::vector<PhiEdit>& edits) {
    std::vector<PhiEdit> pending;
    for(auto id:phis) {
        const auto& inst=body.instructions[id];
        if(inst.flags || inst.sub || inst.result==lowir::kNoId ||
            inst.result>=body.temps.size() || body.temps[inst.result].def!=id ||
            inst.extra_count<4 || inst.extra_count%2 ||
            inst.extra_first>body.operands.size() ||
            inst.extra_count>body.operands.size()-inst.extra_first) return false;
        auto existing=std::find_if(edits.begin(),edits.end(),
            [id](const PhiEdit& edit){return edit.instruction==id;});
        std::vector<lowir::Value> inputs;
        if(existing!=edits.end()) inputs=existing->inputs;
        else inputs.assign(body.operands.begin()+inst.extra_first,
            body.operands.begin()+inst.extra_first+inst.extra_count);
        if(inputs.size()<4 || inputs.size()%2) return false;
        std::vector<lowir::BlockId> seen;
        std::size_t remove=inputs.size();
        for(std::size_t i=0;i<inputs.size();i+=2) {
            const auto& value=inputs[i];
            const auto& pred=inputs[i+1];
            if(value.is(lowir::ValueKind::None) || value.is(lowir::ValueKind::Block) ||
                !pred.is(lowir::ValueKind::Block) || pred.index>=body.blocks.size() ||
                std::find(seen.begin(),seen.end(),pred.index)!=seen.end()) return false;
            seen.push_back(pred.index);
            // The original CFG includes removed edges as well as retained ones.
            auto edge=std::find_if(cfg.edges.begin(),cfg.edges.end(),
                [&](const LowirFeasibleEdge& e){return e.from==pred.index && e.to==to;});
            if(edge==cfg.edges.end()) return false;
            if(pred.index==from) remove=i;
        }
        // Check that every original predecessor still represented in the
        // planned inputs is present, except edges already removed by this pass.
        for(const auto& edge:cfg.edges) {
            if(edge.to!=to) continue;
            bool already_removed=false;
            for(const auto& edit:edits) {
                if(edit.instruction!=id) continue;
                if(std::find(seen.begin(),seen.end(),edge.from)==seen.end()) {
                    for(std::size_t i=1;i<inst.extra_count;i+=2) {
                        const auto& original=body.operands[inst.extra_first+i];
                        if(original.is(lowir::ValueKind::Block) && original.index==edge.from)
                            already_removed=true;
                    }
                }
            }
            if(!already_removed && std::find(seen.begin(),seen.end(),edge.from)==seen.end())
                return false;
        }
        if(remove==inputs.size()) return false;
        inputs.erase(inputs.begin()+remove,inputs.begin()+remove+2);
        pending.push_back({id,std::move(inputs)});
    }
    for(auto& edit:pending) {
        auto existing=std::find_if(edits.begin(),edits.end(),
            [&](const PhiEdit& e){return e.instruction==edit.instruction;});
        if(existing==edits.end()) edits.push_back(std::move(edit));
        else existing->inputs=std::move(edit.inputs);
    }
    return true;
}
}

LowirKnownBranchRewriteResult rewrite_lowir_known_branches(lowir::FunctionBody& body,
    Device requested, std::size_t propagation_rounds, std::uint32_t reachability_rounds) {
    LowirKnownBranchRewriteResult out;
    std::vector<std::vector<lowir::InstId>> phis(body.blocks.size());
    // Only placed instructions participate. Unlinked instruction records can
    // remain in the body after earlier passes.
    std::size_t branches=0;
    for(auto block:body.layout) {
        if(block>=body.blocks.size()) {out.error="branch rewrite layout block is out of range";return out;}
        const auto& placed=body.blocks[block];
        if(placed.last==lowir::kNoId || placed.last>=body.instructions.size()) {
            out.error="branch rewrite block has no placed terminator";return out;
        }
        auto op=body.instructions[placed.last].op;
        if(op==lowir::Opcode::Branch) ++branches;
        if(op==lowir::Opcode::IndirectJump) out.unsupported_cfg=true;
        std::size_t visited=0;
        for(auto id=placed.first;id!=lowir::kNoId;) {
            if(id>=body.instructions.size() || ++visited>body.instructions.size()) {
                out.error="branch rewrite instruction is out of range";return out;
            }
            if(body.instructions[id].op==lowir::Opcode::Phi) phis[block].push_back(id);
            if(id==placed.last) break;
            id=body.instructions[id].next;
        }
    }
    out.skipped=branches;
    if(!branches || out.unsupported_cfg) return out;
    auto constants=constprop_lowir(body,requested,propagation_rounds);
    out.propagation_used=constants.used;
    out.propagation_fallback=constants.fallback;
    out.propagation_batches=std::max<std::size_t>(1,constants.fold_batches);
    if(!constants) {out.error=std::move(constants.error);return out;}
    if(!constants.converged || constants.limit_reached) {out.limit_reached=true;return out;}
    auto feasible=lowir_feasible_cfg(body,constants,requested,reachability_rounds);
    out.used=feasible.used;
    out.fallback=requested==Device::automatic && feasible.used==Device::cpu;
    out.cfg_batches=1;
    if(!feasible) {out.error=std::move(feasible.error);return out;}

    std::vector<BranchEdit> branches_to_edit;
    std::vector<PhiEdit> phis_to_edit;
    for(const auto& edge:feasible.edges) {
        if(!edge.eliminated || edge.from>=body.blocks.size() || edge.to>=body.blocks.size() ||
            edge.instruction>=body.instructions.size()) continue;
        const auto id=edge.instruction;
        const auto& inst=body.instructions[id];
        if(inst.op!=lowir::Opcode::Branch || inst.flags || inst.sub || inst.result!=lowir::kNoId ||
            inst.extra_count || body.blocks[edge.from].last!=id ||
            !inst.ops[1].is(lowir::ValueKind::Block) || !inst.ops[2].is(lowir::ValueKind::Block) ||
            inst.ops[1].index==inst.ops[2].index ||
            (inst.ops[1].index!=edge.to && inst.ops[2].index!=edge.to)) continue;
        if(std::any_of(branches_to_edit.begin(),branches_to_edit.end(),
            [id](const BranchEdit& edit){return edit.instruction==id;})) continue;
        const auto taken=inst.ops[1].index==edge.to?inst.ops[2].index:inst.ops[1].index;
        if(taken>=body.blocks.size()) continue;
        // Reserve representable operand offsets before accepting the edge.
        std::size_t appended=0;
        for(const auto& edit:phis_to_edit) appended+=edit.inputs.size();
        const auto max_offset=std::numeric_limits<decltype(lowir::Instruction{}.extra_first)>::max();
        bool fits=true;
        for(auto phi:phis[edge.to]) {
            if(std::any_of(phis_to_edit.begin(),phis_to_edit.end(),
                [phi](const PhiEdit& edit){return edit.instruction==phi;})) continue;
            const auto count=body.instructions[phi].extra_count;
            if(body.operands.size()>max_offset || appended>max_offset-body.operands.size() ||
                count>max_offset-body.operands.size()-appended) {fits=false;break;}
            appended+=count;
        }
        if(!fits) continue;
        if(!plan_phi_removal(body,feasible,edge.from,edge.to,phis[edge.to],phis_to_edit)) continue;
        branches_to_edit.push_back({id,taken});
    }
    // Append new operand slices so other instructions sharing old slices are
    // unaffected. No instruction or block is moved or renumbered.
    for(const auto& edit:phis_to_edit) {
        auto& inst=body.instructions[edit.instruction];
        inst.extra_first=static_cast<decltype(inst.extra_first)>(body.operands.size());
        inst.extra_count=static_cast<decltype(inst.extra_count)>(edit.inputs.size());
        body.operands.insert(body.operands.end(),edit.inputs.begin(),edit.inputs.end());
    }
    for(const auto& edit:branches_to_edit) {
        auto& inst=body.instructions[edit.instruction];
        inst.op=lowir::Opcode::Jump;
        inst.sub=0;
        inst.ops[0]=lowir::Value::block(edit.taken);
        inst.ops[1]=lowir::Value{};
        inst.ops[2]=lowir::Value{};
        inst.extra_first=0;
        inst.extra_count=0;
        ++out.rewritten;
    }
    out.skipped-=out.rewritten;
    return out;
}
} }

#include "gpu_compile/lowir_stack_lifetime_cfg.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <tuple>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {

struct Point {
    lowir::InstId id;
    lowir::BlockId block;
    const lowir::Instruction* inst;
};

struct Allocation {
    lowir::InstId instruction;
    lowir::TempId temp;
};

struct Save {
    lowir::TempId temp;
    std::vector<std::uint32_t> allocations_at_save;
};

struct FlowNode {
    std::vector<std::uint32_t> predecessors;
    std::vector<std::uint32_t> successors;
    std::vector<std::uint32_t> generate;
    std::vector<std::uint32_t> use;
    std::size_t source_byte_offset = 0;
};

// Local LifetimeFlowGraph/solve_lifetime_flow form: may-invalid facts join by union. Nodes are
// individual instructions, so transfers and diagnostics retain LowIR source
// locations rather than collapsing observations to block boundaries.
struct LifetimeFlowGraph {
    std::vector<FlowNode> nodes;
};

struct LifetimeFlowResult {
    std::vector<std::vector<std::uint32_t>> in;
    std::vector<std::vector<std::uint32_t>> out;
    std::uint32_t rounds = 0;
    bool converged=false;
};

LifetimeFlowResult solve_lifetime_flow(const LifetimeFlowGraph& graph, std::uint32_t maximum_rounds) {
    LifetimeFlowResult result;
    result.in.resize(graph.nodes.size());
    result.out.resize(graph.nodes.size());
    bool changed = true;
    while (changed && result.rounds < maximum_rounds) {
        changed = false;
        ++result.rounds;
        for (std::uint32_t n = 0; n < graph.nodes.size(); ++n) {
            std::vector<std::uint32_t> incoming;
            for (std::uint32_t p : graph.nodes[n].predecessors) {
                incoming.insert(incoming.end(), result.out[p].begin(), result.out[p].end());
            }
            std::sort(incoming.begin(), incoming.end());
            incoming.erase(std::unique(incoming.begin(), incoming.end()), incoming.end());
            auto outgoing = incoming;
            outgoing.insert(outgoing.end(), graph.nodes[n].generate.begin(), graph.nodes[n].generate.end());
            std::sort(outgoing.begin(), outgoing.end());
            outgoing.erase(std::unique(outgoing.begin(), outgoing.end()), outgoing.end());
            if (incoming != result.in[n] || outgoing != result.out[n]) {
                result.in[n] = std::move(incoming);
                result.out[n] = std::move(outgoing);
                changed = true;
            }
        }
    }
    result.converged=!changed;
    return result;
}

bool pointer_temp(const lowir::FunctionBody& body, lowir::Value value) {
    return value.is(lowir::ValueKind::Temp) && value.index < body.temps.size() &&
        body.temps[value.index].type.is_pointer();
}

std::vector<std::uint32_t> fact_union(const std::vector<std::uint32_t>& a,
                                      const std::vector<std::uint32_t>& b) {
    std::vector<std::uint32_t> out = a;
    out.insert(out.end(), b.begin(), b.end());
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

bool has_fact(const std::vector<std::uint32_t>& facts, std::uint32_t id) {
    return std::binary_search(facts.begin(), facts.end(), id);
}

// Exact fixed object-frame leaf region witness. Only the demonstrated
// four local slots/six scalar loads are considered; never treat a general
// known pointer origin, dynamic allocation or returned borrow as proof.
std::vector<LowirFixedFrameRead> fixed_frame_reads(const lowir::FunctionBody& body,
    const LowirPointerOrigins& origins,const LowirCfg& cfg,const std::vector<Point>& points) {
    using namespace lowir;
    if(body.parameter_count||body.pointer_bytes!=8||body.slots.size()!=4||points.empty()||
       points.size()!=body.instructions.size()||points.size()>256||body.temps.size()>256||
       body.operands.size()>1024||cfg.block_ids.size()>64||!body.code_labels.empty())return {};
    for(const auto& slot:body.slots)
        if(slot.kind!=SlotKind::Plain||slot.type!=Type::object(24,3))return {};
    // Require a known reachable CFG (ordinary Branch/Jump/Return only)
    // with no stack epoch or opaque stack-changing action.
    std::vector<bool> reachable(cfg.block_ids.size(),false);
    if(cfg.entry>=reachable.size())return {};
    reachable[cfg.entry]=true;
    for(std::size_t round=0;round<reachable.size();++round)
        for(std::size_t i=0;i<reachable.size();++i)
            for(std::uint32_t e=cfg.predecessor_offsets[i];e<cfg.predecessor_offsets[i+1];++e)
                if(reachable[cfg.predecessors[e]])reachable[i]=true;
    if(std::find(reachable.begin(),reachable.end(),false)!=reachable.end())return {};
    for(auto b:cfg.block_ids) {
        auto op=body.instructions[body.blocks[b].last].op;
        if(op!=Opcode::Branch&&op!=Opcode::Jump&&op!=Opcode::Return)return {};
    }
    // Bounded one-pass exact use/definition inventory, including every
    // extra operand. A chain temporary cannot feed another access/call.
    std::vector<std::uint32_t> position(body.instructions.size(),kNoId);
    std::vector<std::uint32_t> uses(body.temps.size(),0),last_use(body.temps.size(),kNoId);
    const auto use=[&](Value v,InstId id) {
        if(!v.is(ValueKind::Temp))return true;
        if(v.index>=uses.size())return false;
        ++uses[v.index];last_use[v.index]=id;return true;
    };
    for(std::uint32_t n=0;n<points.size();++n) {
        const auto& p=points[n];const auto& i=*p.inst;
        if(i.op==Opcode::StackSave||i.op==Opcode::StackAlloc||i.op==Opcode::StackRestore||
           i.op==Opcode::Asm||i.op==Opcode::IndirectJump||
           i.extra_first>body.operands.size()||i.extra_count>body.operands.size()-i.extra_first)return {};
        if(p.id>=position.size()||position[p.id]!=kNoId)return {};
        position[p.id]=n;
        for(auto v:i.ops)if(!use(v,p.id))return {};
        for(std::uint32_t j=0;j<i.extra_count;++j)if(!use(body.operands[i.extra_first+j],p.id))return {};
    }
    // Actual may-origin rows are necessary but not sufficient. Confirm
    // sorted unique temp identities rather than treating duplicates as proof.
    for(std::size_t i=1;i<origins.rows.size();++i)
        if(origins.rows[i-1].temp>=origins.rows[i].temp)return {};
    const auto exact_origin=[&](TempId t,SlotId slot) {
        const auto row=std::lower_bound(origins.rows.begin(),origins.rows.end(),t,
            [](const LowirPointerOriginRow& r,TempId id){return r.temp<id;});
        return row!=origins.rows.end()&&row->temp==t&&!row->unknown&&row->origins.size()==1&&
            row->origins[0].kind==PointerOriginKind::slot&&row->origins[0].id==slot;
    };
    std::vector<LowirFixedFrameRead> result;
    std::array<unsigned,4> masks{};
    for(const auto& point:points) {
        const auto& load=*point.inst;
        if(load.op==Opcode::Store)return {};
        if(load.op!=Opcode::Load)continue;
        if(result.size()==6||load.flags||load.extra_count||load.ops[1].kind!=ValueKind::None||
           load.ops[2].kind!=ValueKind::None||load.result>=body.temps.size()||
           body.temps[load.result].def!=point.id||body.temps[load.result].type!=load.type)return {};
        const auto width=load.type==Type::scalar(TypeKind::U8)?1u:
            load.type==Type::scalar(TypeKind::I64)?8u:0u;
        if(!width)return {};
        Value current=load.ops[0];const auto address=current;
        InstId use_id=point.id;std::array<TempId,4> chain{};std::array<std::uint64_t,3> offsets{};
        std::uint32_t depth=0;SlotId slot=kNoId;
        while(true) {
            if(!pointer_temp(body,current)||depth>=chain.size()||uses[current.index]!=1||
               last_use[current.index]!=use_id)return {};
            const auto def=body.temps[current.index].def;
            if(def>=position.size()||position[def]==kNoId||position[use_id]==kNoId||
               position[def]>=position[use_id]||points[position[def]].block!=point.block)return {};
            const auto& i=body.instructions[def];
            if(i.result!=current.index||i.flags||i.extra_count||i.ops[2].kind!=ValueKind::None)return {};
            chain[depth]=current.index;
            if(i.op==Opcode::Addr) {
                if(i.type!=body.pointer_type()||i.ops[1].kind!=ValueKind::None||
                   !i.ops[0].is(ValueKind::Slot)||i.ops[0].index>=body.slots.size())return {};
                slot=i.ops[0].index;break;
            }
            if(depth>=offsets.size()||i.op!=Opcode::Index||i.type!=Type::scalar(TypeKind::I8)||
               i.sub!=ir_model::IPK_FIELD||i.index_bounds()!=IndexBounds::InBounds||
               !i.ops[1].is(ValueKind::Integer)||i.ops[1].index>=body.literals.size())return {};
            const auto& lit=body.literals[i.ops[1].index];
            if(lit.high||lit.low>8)return {};
            offsets[depth++]=lit.low;use_id=def;current=i.ops[0];
        }
        if(depth!=2&&depth!=3)return {};
        // Only actual field offsets 0,0[,0/8] (walking backwards)
        // and widths 8 or 1/8, never arbitrary in-object bytes.
        if(offsets[1]||offsets[2])return {};
        const auto offset=static_cast<unsigned>(offsets[0]);unsigned bit=0;
        if(depth==2&&width==8&&offset==0)bit=1;
        else if(depth==3&&width==1&&offset==0)bit=2;
        else if(depth==3&&width==8&&offset==8)bit=4;
        else return {};
        for(std::uint32_t j=0;j<=depth;++j)if(!exact_origin(chain[j],slot))return {};
        if(masks[slot]&bit)return {};
        masks[slot]|=bit;result.push_back({point.id,address.index,slot,offset,width,depth});
    }
    unsigned values=0,errors=0;
    for(auto mask:masks){if(mask==1)++values;else if(mask==6)++errors;else return {};}
    if(values!=2||errors!=2||result.size()!=6)return {};
    return result;
}

} // namespace

Outcome<LowirStackLifetimeResult> analyze_lowir_stack_lifetimes(
    const lowir::FunctionBody& body, const LowirPointerOrigins& pointer_origins,
    Device requested, std::uint32_t maximum_rounds) {
    // The current transfer is a finite monotone may analysis. Keep the device
    // field explicit for parity with the shared flow-analysis interfaces.
    (void)requested;
    LowirStackLifetimeResult result;
    result.used = Device::cpu;

    const auto cfg_outcome = lower_cfg(body);
    if (!cfg_outcome) return {{},Device::cpu,cfg_outcome.error};
    const LowirCfg& cfg = cfg_outcome.value;

    std::vector<Point> points;
    std::vector<std::vector<std::uint32_t>> block_points(body.blocks.size());
    std::vector<bool> visited(body.instructions.size(), false);
    for (std::uint32_t dense = 0; dense < cfg.block_ids.size(); ++dense) {
        const lowir::BlockId block_id = cfg.block_ids[dense];
        if (block_id >= body.blocks.size()) continue;
        const auto& block = body.blocks[block_id];
        lowir::InstId id = block.first;
        while (id != lowir::kNoId && id < body.instructions.size() && !visited[id]) {
            visited[id] = true;
            const std::uint32_t point = static_cast<std::uint32_t>(points.size());
            points.push_back({id, block_id, &body.instructions[id]});
            block_points[block_id].push_back(point);
            if (id == block.last) break;
            id = body.instructions[id].next;
        }
        if (block.first != lowir::kNoId && (block_points[block_id].empty() ||
            points[block_points[block_id].back()].id != block.last)) {
            const lowir::InstId at = block.last < body.instructions.size() ? block.last : block.first;
            result.unsupported.push_back({at, block_id,
                at < body.instructions.size() ? body.location_of(body.instructions[at]) : lowir::DebugLocation{},
                StackLifetimeUnsupportedKind::malformed_block_chain});
        }
    }

    LifetimeFlowGraph graph;
    graph.nodes.resize(points.size());
    for (std::uint32_t b = 0; b < block_points.size(); ++b) {
        const auto& sequence = block_points[b];
        for (std::size_t i = 1; i < sequence.size(); ++i)
            graph.nodes[sequence[i]].predecessors.push_back(sequence[i - 1]);
    }
    for (std::uint32_t dense = 0; dense < cfg.block_ids.size(); ++dense) {
        const lowir::BlockId block_id = cfg.block_ids[dense];
        if (block_id >= body.blocks.size() || block_points[block_id].empty()) continue;
        const std::uint32_t first = block_points[block_id].front();
        for (std::uint32_t edge = cfg.predecessor_offsets[dense]; edge < cfg.predecessor_offsets[dense + 1]; ++edge) {
            const std::uint32_t pred_dense = cfg.predecessors[edge];
            if (pred_dense >= cfg.block_ids.size()) continue;
            const lowir::BlockId pred = cfg.block_ids[pred_dense];
            if (pred < block_points.size() && !block_points[pred].empty())
                graph.nodes[first].predecessors.push_back(block_points[pred].back());
        }
    }
    for (std::uint32_t n = 0; n < graph.nodes.size(); ++n) {
        auto& predecessors = graph.nodes[n].predecessors;
        std::sort(predecessors.begin(), predecessors.end());
        predecessors.erase(std::unique(predecessors.begin(), predecessors.end()), predecessors.end());
    }

    std::map<lowir::InstId, std::uint32_t> allocation_fact;
    std::vector<Allocation> allocations;
    for (const auto& point : points) {
        const auto& inst = *point.inst;
        if (inst.op == lowir::Opcode::StackAlloc && inst.result < body.temps.size() &&
            body.temps[inst.result].type.is_pointer()) {
            const auto fact = static_cast<std::uint32_t>(allocations.size());
            allocation_fact.emplace(point.id, fact);
            allocations.push_back({point.id, inst.result});
        }
    }

    // A save captures the allocation identities known to have executed on
    // each path. The capture set is conservative at joins; unknown restores
    // invalidate every tracked allocation and are reported explicitly.
    std::vector<std::vector<std::uint32_t>> save_capture(body.temps.size());
    std::vector<std::vector<std::uint32_t>> invalidated(points.size());
    std::vector<std::vector<Save>> save_stacks(body.blocks.size());
    std::vector<std::vector<std::uint32_t>> active(body.blocks.size());
    for (std::uint32_t n = 0; n < points.size(); ++n) {
        const auto& point = points[n];
        const auto& inst = *point.inst;
        auto& live = active[point.block];
        auto& saves = save_stacks[point.block];
        if (inst.op == lowir::Opcode::StackSave && inst.result < body.temps.size() &&
            body.temps[inst.result].type.is_pointer()) {
            save_capture[inst.result] = live;
            saves.push_back({inst.result, live});
        } else if (inst.op == lowir::Opcode::StackAlloc) {
            auto fact = allocation_fact.find(point.id);
            if (fact != allocation_fact.end()) live.push_back(fact->second);
        } else if (inst.op == lowir::Opcode::StackRestore) {
            if (!pointer_temp(body, inst.ops[0])) {
                for (std::uint32_t f = 0; f < allocations.size(); ++f) invalidated[n].push_back(f);
                result.unsupported.push_back({point.id, point.block, body.location_of(inst),
                    StackLifetimeUnsupportedKind::untracked_restore});
                live.clear(); saves.clear();
            } else {
                auto save = std::find_if(saves.begin(), saves.end(), [&](const Save& s) { return s.temp == inst.ops[0].index; });
                if (save == saves.end()) {
                    for (std::uint32_t f = 0; f < allocations.size(); ++f) invalidated[n].push_back(f);
                    result.unsupported.push_back({point.id, point.block, body.location_of(inst),
                        StackLifetimeUnsupportedKind::untracked_restore});
                    live.clear(); saves.clear();
                } else {
                    for (std::uint32_t f : live)
                        if (!std::binary_search(save->allocations_at_save.begin(), save->allocations_at_save.end(), f))
                            invalidated[n].push_back(f);
                    live = save->allocations_at_save;
                    saves.erase(save + 1, saves.end());
                }
            }
        }
        graph.nodes[n].generate = invalidated[n];
    }

    const LifetimeFlowResult flow = solve_lifetime_flow(graph, maximum_rounds);
    if(!flow.converged)return {{},Device::cpu,"stack lifetime flow reached its round limit"};
    result.rounds = flow.rounds;
    if(result.unsupported.empty())result.fixed_frame_reads=fixed_frame_reads(body,pointer_origins,cfg,points);
    for (std::uint32_t n = 0; n < points.size(); ++n) {
        const auto& point = points[n];
        const auto& inst = *point.inst;
        if (inst.op != lowir::Opcode::Load && inst.op != lowir::Opcode::Store) continue;
        const bool load = inst.op == lowir::Opcode::Load;
        const lowir::Value address = inst.ops[load ? 0 : 1];
        if (!pointer_temp(body, address)) continue;
        auto found = std::find_if(allocations.begin(), allocations.end(), [&](const Allocation& a) {
            return a.temp == address.index;
        });
        if (found == allocations.end()) {
            // This exact independent row proves fixed frame storage,
            // outside dynamic checkpoint invalidation only.
            const auto covered=std::find_if(result.fixed_frame_reads.begin(),result.fixed_frame_reads.end(),
                [&](const LowirFixedFrameRead& r){return r.instruction==point.id&&r.address_temp==address.index;});
            if(covered!=result.fixed_frame_reads.end())continue;
            const auto origin = std::find_if(pointer_origins.rows.begin(), pointer_origins.rows.end(),
                [&](const LowirPointerOriginRow& row) { return row.temp == address.index; });
            if (origin != pointer_origins.rows.end() && (origin->unknown || !origin->origins.empty()))
                result.unsupported.push_back({point.id, point.block, body.location_of(inst),
                    StackLifetimeUnsupportedKind::unknown_or_derived_address});
            continue;
        }
        const std::uint32_t fact = static_cast<std::uint32_t>(found - allocations.begin());
        if (!has_fact(flow.in[n], fact)) continue;
        lowir::InstId restore = lowir::kNoId;
        std::vector<std::uint32_t> frontier=graph.nodes[n].predecessors;
        std::vector<bool> visited_restore(points.size(),false);
        for(std::size_t i=0;i<frontier.size() && restore==lowir::kNoId;++i) {
            const auto p=frontier[i];
            if(p>=points.size() || visited_restore[p] || !has_fact(flow.out[p],fact))continue;
            visited_restore[p]=true;
            if(has_fact(invalidated[p],fact))restore=points[p].id;
            else frontier.insert(frontier.end(),graph.nodes[p].predecessors.begin(),
                graph.nodes[p].predecessors.end());
        }
        if (restore == lowir::kNoId) continue;
        result.observations.push_back({point.id, address.index, found->instruction, restore,
            point.block, body.location_of(inst), load ? StackLifetimeAccessKind::load : StackLifetimeAccessKind::store});
    }
    std::sort(result.observations.begin(), result.observations.end(), [](const auto& a, const auto& b) {
        return std::tie(a.instruction, a.address_temp, a.allocation, a.restore) <
               std::tie(b.instruction, b.address_temp, b.allocation, b.restore);
    });
    std::sort(result.unsupported.begin(), result.unsupported.end(), [](const auto& a, const auto& b) {
        return std::tie(a.instruction, a.kind) < std::tie(b.instruction, b.kind);
    });
    return {std::move(result),Device::cpu,{}};
}

}} // namespace cxc::gpu_compile

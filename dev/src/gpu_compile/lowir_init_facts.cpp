#include "lowir_init_facts.hpp"

#include <stdexcept>
#include <utility>

namespace cxc { namespace gpu_compile {
namespace {
using namespace lowir_model;

bool scalar_slot(Type type)
{
    return type.is_integer() || type.is_float() || type.is_pointer();
}

// The local-only initialization graph allows a direct call with numeric
// values, never a local address/pointer/object argument or an indirect
// signature. The surrounding whole-body validation still rejects address
// taking, non-slot memory and exception-handler instructions.
bool numeric_value_call(const lowir::FunctionBody& body, const lowir::Instruction& inst)
{
    if (inst.ops[0].kind != ValueKind::Symbol || inst.flags != 0 ||
        inst.ops[1].kind != ValueKind::None || inst.ops[2].kind != ValueKind::None ||
        (!inst.type.is_void() && !inst.type.is_integer() && !inst.type.is_float()) ||
        (inst.extra_count != 0 && static_cast<std::uint64_t>(inst.extra_first) +
            inst.extra_count > body.operands.size()))
        return false;
    for (std::uint32_t k = 0; k < inst.extra_count; ++k) {
        const auto arg = body.operands[inst.extra_first + k];
        if (arg.kind == ValueKind::Temp) {
            if (arg.index >= body.temps.size() ||
                (!body.temps[arg.index].type.is_integer() && !body.temps[arg.index].type.is_float()))
                return false;
        } else if ((arg.kind != ValueKind::Integer && arg.kind != ValueKind::Float) ||
                   arg.index >= body.literals.size()) {
            return false;
        }
    }
    return true;
}

bool ordinary_op(Opcode op)
{
    switch (op) {
    case Opcode::Const:
    case Opcode::Copy:
    case Opcode::Unary:
    case Opcode::Binary:
    case Opcode::Compare:
    case Opcode::Select:
    case Opcode::Convert:
    case Opcode::Jump:
    case Opcode::Branch:
    case Opcode::Switch:
    case Opcode::Call:
    case Opcode::Return:
    case Opcode::Unreachable:
        return true;
    default:
        return false;
    }
}
}

LowirInitFacts lower_init_facts(const lowir::FunctionBody& body)
{
    using namespace lowir_model;
    LowirInitFacts g;
    auto fail = [&](const char* why, std::uint32_t inst = UINT32_MAX) {
        g.unsupported = why;
        g.unsupported_inst = inst;
    };
    std::vector<std::uint32_t> slot_fact(body.slots.size(), UINT32_MAX);
    for (std::size_t s = 0; s < body.slots.size(); ++s) {
        if (!scalar_slot(body.slots[s].type))
            continue;
        if (g.fact_to_slot.size() == 64) {
            fail("more than 64 scalar slots");
            return g;
        }
        slot_fact[s] = static_cast<std::uint32_t>(g.fact_to_slot.size());
        g.fact_to_slot.push_back(static_cast<std::uint32_t>(s));
    }
    if (body.layout.empty()) {
        fail("empty function layout");
        return g;
    }

    g.nodes.push_back(StrictNode{});
    const auto count = g.fact_to_slot.size();
    g.nodes[0].generate = count == 64 ? UINT64_MAX : (std::uint64_t(1) << count) - 1;
    g.node_to_inst.push_back(UINT32_MAX);
    g.node_locations.push_back({0, 0, 0});
    std::vector<std::uint32_t> first(body.blocks.size(), UINT32_MAX);
    std::vector<std::uint32_t> last(body.blocks.size(), UINT32_MAX);
    std::vector<bool> seen(body.instructions.size(), false);
    std::vector<bool> placed(body.blocks.size(), false);

    for (auto b : body.layout) {
        if (b >= body.blocks.size() || placed[b]) {
            fail("invalid block layout");
            return g;
        }
        placed[b] = true;
        auto id = body.blocks[b].first;
        while (id != kNoId) {
            if (id >= body.instructions.size() || seen[id]) {
                fail("invalid instruction list", id);
                return g;
            }
            seen[id] = true;
            const auto& inst = body.instructions[id];
            if (inst.location > body.locations.size()) {
                fail("invalid debug location", id);
                return g;
            }
            if (inst.op == Opcode::Switch) {
                // Switch case operands are literal/target pairs, not memory
                // effects. Reject malformed lists before reading any case.
                if (inst.extra_count % 2 != 0 ||
                    (inst.extra_count != 0 && static_cast<std::uint64_t>(inst.extra_first) +
                        inst.extra_count > body.operands.size())) {
                    fail("invalid switch case operands", id);
                    return g;
                }
                for (std::uint32_t k = 0; k < inst.extra_count; k += 2) {
                    const auto key = body.operands[inst.extra_first + k];
                    if (key.kind != ValueKind::Integer || key.index >= body.literals.size() ||
                        body.operands[inst.extra_first + k + 1].kind != ValueKind::Block) {
                        fail("invalid switch case operands", id);
                        return g;
                    }
                }
            } else if (inst.op == Opcode::Call) {
                if (!numeric_value_call(body, inst)) {
                    fail("unsupported call or possible alias escape", id);
                    return g;
                }
            } else if (inst.extra_count != 0) {
                fail("extended operands are unsupported", id);
                return g;
            }
            if (inst.op != Opcode::Load && inst.op != Opcode::Store && !ordinary_op(inst.op)) {
                fail("unsupported opcode or possible alias escape", id);
                return g;
            }
            StrictNode node;
            int address_operand = -1;
            if (inst.op == Opcode::Load || inst.op == Opcode::Store) {
                // A store may encode its address in either operand. Require
                // exactly one direct slot operand and a matching value type.
                for (int i = 0; i < 3; ++i) {
                    if (inst.ops[i].kind == ValueKind::Slot) {
                        if (address_operand != -1) {
                            fail("multiple slot operands", id);
                            return g;
                        }
                        address_operand = i;
                    }
                }
                if (address_operand < 0 ||
                    (inst.op == Opcode::Load && address_operand != 0) ||
                    (inst.op == Opcode::Store && address_operand > 1)) {
                    fail("indirect or unsupported memory access", id);
                    return g;
                }
                const auto slot = inst.ops[address_operand].index;
                if (slot >= slot_fact.size() || slot_fact[slot] == UINT32_MAX ||
                    inst.type != body.slots[slot].type) {
                    fail("access is not a full scalar slot access", id);
                    return g;
                }
                const auto bit = std::uint64_t(1) << slot_fact[slot];
                if (inst.op == Opcode::Load)
                    node.use_mask = bit;
                else
                    node.kill = bit;
            }
            for (int i = 0; i < 3; ++i) {
                if (inst.ops[i].kind == ValueKind::Slot && i != address_operand) {
                    fail("slot address escapes or has unsupported use", id);
                    return g;
                }
            }
            const auto n = static_cast<std::uint32_t>(g.nodes.size());
            if (first[b] == UINT32_MAX)
                first[b] = n;
            else
                node.predecessors.push_back(last[b]);
            last[b] = n;
            g.nodes.push_back(std::move(node));
            g.node_to_inst.push_back(id);
            g.node_locations.push_back(body.location_of(inst));
            if (id == body.blocks[b].last) {
                if (!is_terminator(inst.op)) {
                    fail("block lacks a supported terminator", id);
                    return g;
                }
                break;
            }
            if (is_terminator(inst.op)) {
                fail("terminator before block end", id);
                return g;
            }
            id = inst.next;
        }
        if (first[b] == UINT32_MAX || g.node_to_inst[last[b]] != body.blocks[b].last) {
            fail("incomplete block instruction list");
            return g;
        }
    }

    g.nodes[first[body.layout.front()]].predecessors.push_back(0);
    for (auto b : body.layout) {
        const auto n = last[b];
        const auto id = g.node_to_inst[n];
        const auto& term = body.instructions[id];
        auto edge = [&](Value target) {
            if (target.kind != ValueKind::Block || target.index >= first.size() ||
                first[target.index] == UINT32_MAX)
                return false;
            g.nodes[first[target.index]].predecessors.push_back(n);
            return true;
        };
        if (term.op == Opcode::Jump && !edge(term.ops[0])) {
            fail("invalid jump target", id);
            return g;
        }
        if (term.op == Opcode::Branch && (!edge(term.ops[1]) || !edge(term.ops[2]))) {
            fail("invalid branch target", id);
            return g;
        }
        if (term.op == Opcode::Switch) {
            // Every possible target contributes to may-uninitialized facts.
            if (!edge(term.ops[1])) {
                fail("invalid switch target", id);
                return g;
            }
            for (std::uint32_t k = 1; k < term.extra_count; k += 2) {
                if (!edge(body.operands[term.extra_first + k])) {
                    fail("invalid switch target", id);
                    return g;
                }
            }
        }
    }
    return g;
}

Outcome<StrictFactsResult> analyze_init_facts(
    const LowirInitFacts& graph, Device requested, std::uint32_t maximum_rounds)
{
    if (!graph.supported() || graph.nodes.empty())
        throw std::invalid_argument("cannot analyze unsupported LowIR initialization graph");
    return analyze_strict_facts(graph.nodes, requested, maximum_rounds);
}

std::vector<LowirInitDiagnostic> init_diagnostics(
    const LowirInitFacts& graph, const StrictFactsResult& result)
{
    std::vector<LowirInitDiagnostic> out;
    if (!graph.supported())
        return out;
    for (const auto& d : result.diagnostics) {
        if (d.node_index >= graph.node_to_inst.size() || d.fact_id >= graph.fact_to_slot.size())
            continue;
        const auto id = graph.node_to_inst[d.node_index];
        if (id != UINT32_MAX)
            out.push_back({graph.fact_to_slot[d.fact_id], id, graph.node_locations[d.node_index], {}, {},
                d.fact_id < graph.fact_to_field_offset.size() ? graph.fact_to_field_offset[d.fact_id] : UINT64_MAX});
    }
    return out;
}

} } // namespace cxc::gpu_compile

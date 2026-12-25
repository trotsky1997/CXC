#include "lowir_slot_init_partitions.hpp"

#include <algorithm>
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

struct SlotFact {
    std::size_t partition;
    std::uint64_t bit;
};
}

LowirSlotInitPartitions lower_slot_init_partitions(const lowir::FunctionBody& body)
{
    using namespace lowir_model;
    LowirSlotInitPartitions out;
    auto fail = [&](const char* why, std::uint32_t inst = UINT32_MAX) {
        out.partitions.clear();
        out.unsupported = why;
        out.unsupported_inst = inst;
    };
    const std::size_t capacity = lowir_slot_init_bits_per_partition *
        lowir_slot_init_max_partitions;
    std::vector<SlotFact> facts(body.slots.size(), {lowir_slot_init_max_partitions, 0});
    std::size_t count = 0;
    for (std::size_t s = 0; s < body.slots.size(); ++s) {
        if (!scalar_slot(body.slots[s].type))
            continue;
        if (count == capacity || s >= UINT32_MAX) {
            fail("scalar slot partition limit exceeded");
            return out;
        }
        const auto p = count / lowir_slot_init_bits_per_partition;
        const auto bit = std::uint64_t(1) << (count % lowir_slot_init_bits_per_partition);
        if (p == out.partitions.size())
            out.partitions.emplace_back();
        facts[s] = {p, bit};
        out.partitions[p].fact_to_slot.push_back(static_cast<std::uint32_t>(s));
        ++count;
    }
    if (body.layout.empty()) {
        fail("empty function layout");
        return out;
    }
    // Retain the single-graph behavior for functions with no scalar slots.
    if (out.partitions.empty())
        out.partitions.emplace_back();
    for (auto& g : out.partitions) {
        StrictNode seed;
        const auto size = g.fact_to_slot.size();
        seed.generate = size == 64 ? UINT64_MAX : (std::uint64_t(1) << size) - 1;
        g.nodes.push_back(seed);
        g.node_to_inst.push_back(UINT32_MAX);
        g.node_locations.push_back({0, 0, 0});
    }

    std::vector<std::uint32_t> first(body.blocks.size(), UINT32_MAX);
    std::vector<std::uint32_t> last(body.blocks.size(), UINT32_MAX);
    std::vector<bool> seen(body.instructions.size(), false);
    std::vector<bool> placed(body.blocks.size(), false);
    auto& shape = out.partitions.front();
    for (auto b : body.layout) {
        if (b >= body.blocks.size() || placed[b]) {
            fail("invalid block layout");
            return out;
        }
        placed[b] = true;
        auto id = body.blocks[b].first;
        while (id != kNoId) {
            if (id >= body.instructions.size() || seen[id]) {
                fail("invalid instruction list", id);
                return out;
            }
            seen[id] = true;
            const auto& inst = body.instructions[id];
            if (inst.location > body.locations.size()) {
                fail("invalid debug location", id);
                return out;
            }
            if (inst.op == Opcode::Switch) {
                // Switch case operands are literal/target pairs, not memory
                // effects. Reject malformed lists before reading any case.
                if (inst.extra_count % 2 != 0 ||
                    (inst.extra_count != 0 && static_cast<std::uint64_t>(inst.extra_first) +
                        inst.extra_count > body.operands.size())) {
                    fail("invalid switch case operands", id);
                    return out;
                }
                for (std::uint32_t k = 0; k < inst.extra_count; k += 2) {
                    const auto key = body.operands[inst.extra_first + k];
                    if (key.kind != ValueKind::Integer || key.index >= body.literals.size() ||
                        body.operands[inst.extra_first + k + 1].kind != ValueKind::Block) {
                        fail("invalid switch case operands", id);
                        return out;
                    }
                }
            } else if (inst.op == Opcode::Call) {
                if (!numeric_value_call(body, inst)) {
                    fail("unsupported call or possible alias escape", id);
                    return out;
                }
            } else if (inst.extra_count != 0) {
                fail("extended operands are unsupported", id);
                return out;
            }
            if (inst.op != Opcode::Load && inst.op != Opcode::Store && !ordinary_op(inst.op)) {
                fail("unsupported opcode or possible alias escape", id);
                return out;
            }
            int address_operand = -1;
            SlotFact access{lowir_slot_init_max_partitions, 0};
            if (inst.op == Opcode::Load || inst.op == Opcode::Store) {
                for (int i = 0; i < 3; ++i) {
                    if (inst.ops[i].kind == ValueKind::Slot) {
                        if (address_operand != -1) {
                            fail("multiple slot operands", id);
                            return out;
                        }
                        address_operand = i;
                    }
                }
                if (address_operand < 0 ||
                    (inst.op == Opcode::Load && address_operand != 0) ||
                    (inst.op == Opcode::Store && address_operand > 1)) {
                    fail("indirect or unsupported memory access", id);
                    return out;
                }
                const auto slot = inst.ops[address_operand].index;
                if (slot >= facts.size() || facts[slot].bit == 0 ||
                    inst.type != body.slots[slot].type) {
                    fail("access is not a full scalar slot access", id);
                    return out;
                }
                access = facts[slot];
            }
            for (int i = 0; i < 3; ++i) {
                if (inst.ops[i].kind == ValueKind::Slot && i != address_operand) {
                    fail("slot address escapes or has unsupported use", id);
                    return out;
                }
            }
            if (shape.nodes.size() >= UINT32_MAX) {
                fail("instruction graph exceeds node index range", id);
                return out;
            }
            const auto n = static_cast<std::uint32_t>(shape.nodes.size());
            const auto previous = last[b];
            if (first[b] == UINT32_MAX)
                first[b] = n;
            last[b] = n;
            for (std::size_t p = 0; p < out.partitions.size(); ++p) {
                auto& g = out.partitions[p];
                StrictNode node;
                if (previous != UINT32_MAX)
                    node.predecessors.push_back(previous);
                if (access.partition == p) {
                    if (inst.op == Opcode::Load)
                        node.use_mask = access.bit;
                    else
                        node.kill = access.bit;
                }
                g.nodes.push_back(std::move(node));
                g.node_to_inst.push_back(id);
                g.node_locations.push_back(body.location_of(inst));
            }
            if (id == body.blocks[b].last) {
                if (!is_terminator(inst.op)) {
                    fail("block lacks a supported terminator", id);
                    return out;
                }
                break;
            }
            if (is_terminator(inst.op)) {
                fail("terminator before block end", id);
                return out;
            }
            id = inst.next;
        }
        if (first[b] == UINT32_MAX || shape.node_to_inst[last[b]] != body.blocks[b].last) {
            fail("incomplete block instruction list");
            return out;
        }
    }

    for (auto& g : out.partitions)
        g.nodes[first[body.layout.front()]].predecessors.push_back(0);
    for (auto b : body.layout) {
        const auto n = last[b];
        const auto id = shape.node_to_inst[n];
        const auto& term = body.instructions[id];
        auto edge = [&](Value target) {
            if (target.kind != ValueKind::Block || target.index >= first.size() ||
                first[target.index] == UINT32_MAX)
                return false;
            for (auto& g : out.partitions)
                g.nodes[first[target.index]].predecessors.push_back(n);
            return true;
        };
        if (term.op == Opcode::Jump && !edge(term.ops[0])) {
            fail("invalid jump target", id);
            return out;
        }
        if (term.op == Opcode::Branch && (!edge(term.ops[1]) || !edge(term.ops[2]))) {
            fail("invalid branch target", id);
            return out;
        }
        if (term.op == Opcode::Switch) {
            // Every possible target contributes to may-uninitialized facts.
            if (!edge(term.ops[1])) {
                fail("invalid switch target", id);
                return out;
            }
            for (std::uint32_t k = 1; k < term.extra_count; k += 2) {
                if (!edge(body.operands[term.extra_first + k])) {
                    fail("invalid switch target", id);
                    return out;
                }
            }
        }
    }
    return out;
}

std::vector<LowirInitDiagnostic> slot_init_partition_diagnostics(
    const LowirSlotInitPartitions& graphs,
    const std::vector<StrictFactsResult>& results)
{
    if (!graphs.supported() || graphs.partitions.empty() ||
        graphs.partitions.size() != results.size())
        throw std::invalid_argument("initialization partition results do not match graphs");
    std::vector<LowirInitDiagnostic> out;
    for (std::size_t p = 0; p < results.size(); ++p) {
        const auto& g = graphs.partitions[p];
        const auto& r = results[p];
        if (r.in_facts.size() != g.nodes.size() || r.out_facts.size() != g.nodes.size() ||
            g.node_to_inst.size() != g.nodes.size() || g.node_locations.size() != g.nodes.size())
            throw std::invalid_argument("incomplete initialization partition result");
        for (const auto& d : r.diagnostics) {
            if (d.node_index >= g.nodes.size() || d.fact_id >= g.fact_to_slot.size())
                throw std::invalid_argument("invalid initialization partition diagnostic");
        }
        auto part = init_diagnostics(g, r);
        out.insert(out.end(), part.begin(), part.end());
    }
    std::sort(out.begin(), out.end(), [](const LowirInitDiagnostic& a, const LowirInitDiagnostic& b) {
        if (a.instruction != b.instruction)
            return a.instruction < b.instruction;
        return a.slot < b.slot;
    });
    return out;
}

} } // namespace cxc::gpu_compile

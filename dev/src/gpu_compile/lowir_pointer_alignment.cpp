#include "gpu_compile/lowir_pointer_alignment.hpp"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {

bool valid_kind(lowir::Type type)
{
    return static_cast<unsigned>(type.kind()) < lowir::kTypeKindCount;
}

bool pointer_temp(const lowir::FunctionBody& body, lowir::Value value)
{
    return value.is(lowir::ValueKind::Temp) && value.index < body.temps.size() &&
        valid_kind(body.temps[value.index].type) && body.temps[value.index].type.is_pointer();
}

std::uint32_t slot_alignment(const lowir::FunctionBody& body, lowir::Value value)
{
    if (!value.is(lowir::ValueKind::Slot) || value.index >= body.slots.size()) return 1;
    const lowir::Type type = body.slots[value.index].type;
    return valid_kind(type) ? std::max(1u, lowir::data_alignment(type)) : 1;
}

std::uint64_t literal_integer(const lowir::FunctionBody& body, lowir::Value value, bool* ok)
{
    *ok = value.is(lowir::ValueKind::Integer) && value.index < body.literals.size();
    return *ok ? body.literals[value.index].low : 0;
}

std::uint32_t gcd_alignment(std::uint32_t alignment, std::uint64_t offset)
{
    if (offset == 0) return alignment;
    const std::uint64_t low_bit = offset & (~offset + 1);
    return static_cast<std::uint32_t>(std::min<std::uint64_t>(alignment, low_bit));
}

std::uint32_t index_alignment(const lowir::FunctionBody& body, const lowir::Instruction& inst,
    const std::vector<std::uint32_t>& facts)
{
    if (!pointer_temp(body, inst.ops[0])) return 1;
    const std::uint32_t base = facts[inst.ops[0].index];
    bool literal = false;
    const std::uint64_t index = literal_integer(body, inst.ops[1], &literal);
    if (!literal || inst.type.kind_bits >= lowir::kTypeKindCount) return 1;
    const std::uint64_t scale = lowir::storage_bytes(inst.type);
    // The magnitude's low set bit is valid for signed two's-complement
    // literals as well: low-bit divisibility is unchanged by negation.
    const std::uint64_t offset_low = index * scale;
    return gcd_alignment(base, offset_low);
}

} // namespace

LowirPointerAlignment analyze_lowir_pointer_alignment(const lowir::FunctionBody& body)
{
    LowirPointerAlignment result;
    const std::size_t count = body.temps.size();
    std::vector<std::uint32_t> alignment(count, 1);
    // Start with no proven alignment and add only grounded facts.
    bool changed;
    do
    {
        changed = false;
        std::vector<std::uint32_t> next = alignment;
        for (lowir::BlockId block_id : body.layout)
        {
            if (block_id >= body.blocks.size()) continue;
            const lowir::Block& block = body.blocks[block_id];
            lowir::InstId id = block.first;
            std::size_t steps = 0;
            while (id != lowir::kNoId && id < body.instructions.size() && steps++ <= body.instructions.size())
            {
                const lowir::Instruction& inst = body.instructions[id];
                if (inst.result < count && valid_kind(body.temps[inst.result].type) &&
                    body.temps[inst.result].type.is_pointer())
                {
                    std::uint32_t value = 1;
                    switch (inst.op)
                    {
                    case lowir::Opcode::Addr:
                        value = slot_alignment(body, inst.ops[0]);
                        break;
                    case lowir::Opcode::Copy:
                        if (inst.type.is_pointer() && pointer_temp(body, inst.ops[0]))
                            value = alignment[inst.ops[0].index];
                        break;
                    case lowir::Opcode::Index:
                        value = index_alignment(body, inst, alignment);
                        break;
                    case lowir::Opcode::Phi:
                        if (inst.extra_first <= body.operands.size() &&
                            inst.extra_count <= body.operands.size() - inst.extra_first)
                        {
                            bool any = false;
                            value = 16;
                            for (std::uint32_t i = 1; i < inst.extra_count; i += 2)
                            {
                                const lowir::Value incoming = body.operands[inst.extra_first + i];
                                const std::uint32_t incoming_alignment = pointer_temp(body, incoming)
                                    ? alignment[incoming.index] : 1;
                                value = std::min(value, incoming_alignment);
                                any = true;
                            }
                            if (!any) value = 1;
                        }
                        break;
                    case lowir::Opcode::Select:
                        if (pointer_temp(body, inst.ops[1]) && pointer_temp(body, inst.ops[2]))
                            value = std::min(alignment[inst.ops[1].index], alignment[inst.ops[2].index]);
                        break;
                    default:
                        break;
                    }
                    if (value > next[inst.result]) next[inst.result] = value;
                }
                if (id == block.last) break;
                if (inst.next == lowir::kNoId) break;
                id = inst.next;
            }
        }
        for (std::size_t i = 0; i < count; ++i)
            if (next[i] != alignment[i]) changed = true;
        alignment.swap(next);
    } while (changed);

    for (lowir::TempId t = 0; t < count; ++t)
        if (valid_kind(body.temps[t].type) && body.temps[t].type.is_pointer())
            result.rows.push_back(LowirPointerAlignmentRow{t, alignment[t]});
    return result;
}

} } // namespace cxc::gpu_compile

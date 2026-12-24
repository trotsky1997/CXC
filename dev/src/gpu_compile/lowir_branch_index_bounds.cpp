#include "lowir_branch_index_bounds.hpp"
#include <limits>

namespace cxc { namespace gpu_compile {
namespace {

bool add_offset(std::int64_t a, std::int64_t b, std::int64_t& out) {
    if ((b > 0 && a > INT64_MAX - b) ||
        (b < 0 && a < INT64_MIN - b)) return false;
    out = a + b;
    return true;
}

bool scale_offset(std::int64_t n, std::uint64_t width, std::int64_t& out) {
    if (!width || width > static_cast<std::uint64_t>(INT64_MAX)) return false;
    const auto scale = static_cast<std::int64_t>(width);
    if (n > INT64_MAX / scale || n < INT64_MIN / scale) return false;
    out = n * scale;
    return true;
}

bool index_literal(const lowir::FunctionBody& body, lowir::Value value,
                   std::int64_t& out) {
    if (!value.is(lowir::ValueKind::Integer) || value.index >= body.literals.size()) return false;
    const auto& bits = body.literals[value.index];
    if (bits.low <= static_cast<std::uint64_t>(INT64_MAX))
        out = static_cast<std::int64_t>(bits.low);
    else out = -1 - static_cast<std::int64_t>(UINT64_MAX - bits.low);
    return bits.high == (out < 0 ? UINT64_MAX : 0);
}

bool local_base(const lowir::FunctionBody& body, lowir::Value value,
                lowir::SlotId& slot, std::int64_t& offset, std::size_t remaining) {
    using K = lowir::ValueKind;
    using O = lowir::Opcode;
    if (!remaining) return false;
    if (value.is(K::Slot) && value.index < body.slots.size()) {
        slot = value.index;
        offset = 0;
        return true;
    }
    if (!value.is(K::Temp) || value.index >= body.temps.size()) return false;
    const auto id = body.temps[value.index].def;
    if (id >= body.instructions.size()) return false;
    const auto& inst = body.instructions[id];
    if (inst.op == O::Addr && inst.ops[0].is(K::Slot))
        return local_base(body, inst.ops[0], slot, offset, remaining - 1);
    if (inst.op == O::Copy)
        return local_base(body, inst.ops[0], slot, offset, remaining - 1);
    if (inst.op != O::Index ||
        !local_base(body, inst.ops[0], slot, offset, remaining - 1)) return false;
    std::int64_t index, bytes;
    return index_literal(body, inst.ops[1], index) &&
        scale_offset(index, lowir::storage_bytes(inst.type), bytes) &&
        add_offset(offset, bytes, offset);
}

IndexRangeStatus classify_offsets(std::int64_t lo, std::int64_t hi,
                                  std::uint64_t extent) {
    if (lo > hi) return IndexRangeStatus::unknown;
    if (lo >= 0 && static_cast<std::uint64_t>(hi) <= extent)
        return IndexRangeStatus::within_or_one_past;
    if (hi < 0 || (lo >= 0 && static_cast<std::uint64_t>(lo) > extent))
        return IndexRangeStatus::outside;
    return IndexRangeStatus::may_outside;
}

// Convert a bit pattern without implementation-defined unsigned-to-signed casts.
std::int64_t signed_bits(std::uint64_t value, unsigned width) {
    const auto mask = width == 64 ? UINT64_MAX : (UINT64_C(1) << width) - 1;
    const auto sign = UINT64_C(1) << (width - 1);
    value &= mask;
    return value < sign ? static_cast<std::int64_t>(value)
                        : -1 - static_cast<std::int64_t>(mask - value);
}

bool unsigned_interval_as_signed(std::uint64_t lo, std::uint64_t hi,
                                 unsigned width, std::int64_t& out_lo,
                                 std::int64_t& out_hi) {
    if (!width || width > 64 || lo > hi) return false;
    const auto mask = width == 64 ? UINT64_MAX : (UINT64_C(1) << width) - 1;
    if (hi > mask) return false;
    const auto sign = UINT64_C(1) << (width - 1);
    if (lo < sign && hi >= sign) {
        out_lo = signed_bits(sign, width);
        out_hi = signed_bits(sign - 1, width);
    } else {
        out_lo = signed_bits(lo, width);
        out_hi = signed_bits(hi, width);
    }
    return true;
}

bool destination_contains(const lowir::FunctionBody& body, lowir::BlockId block,
                          lowir::InstId instruction) {
    if (block >= body.blocks.size()) return false;
    const auto& b = body.blocks[block];
    auto id = b.first;
    for (std::size_t n = 0; n < body.instructions.size() &&
         id != lowir::kNoId && id < body.instructions.size(); ++n) {
        if (id == instruction) return true;
        if (id == b.last) break;
        id = body.instructions[id].next;
    }
    return false;
}

void set_offsets(LowirIndexRange& row, std::int64_t lo, std::int64_t hi,
                 std::int64_t base, std::uint64_t width) {
    row.status = classify_branch_index_bounds(lo, hi, base, width, row.slot_bytes);
    if (row.status == IndexRangeStatus::unknown) return;
    std::int64_t low_bytes, high_bytes;
    if (!scale_offset(lo, width, low_bytes) || !scale_offset(hi, width, high_bytes) ||
        !add_offset(base, low_bytes, row.minimum_offset) ||
        !add_offset(base, high_bytes, row.maximum_offset))
        row.status = IndexRangeStatus::unknown;
}

} // namespace

IndexRangeStatus classify_branch_index_bounds(std::int64_t minimum,
    std::int64_t maximum, std::int64_t base_offset, std::uint64_t element_bytes,
    std::uint64_t slot_bytes) {
    std::int64_t lo, hi;
    if (minimum > maximum || !scale_offset(minimum, element_bytes, lo) ||
        !scale_offset(maximum, element_bytes, hi) ||
        !add_offset(base_offset, lo, lo) || !add_offset(base_offset, hi, hi))
        return IndexRangeStatus::unknown;
    return classify_offsets(lo, hi, slot_bytes);
}

std::vector<LowirBranchIndexBounds> lowir_branch_index_bounds(
    const lowir::Program& program, const lowir::FunctionBody& body,
    const LowirSignedRanges& ranges,
    const std::vector<LowirSignedBranchRangeObservation>& signed_edges,
    const std::vector<LowirBranchRangeObservation>& unsigned_edges,
    const std::vector<unsigned>& unsigned_widths) {
    std::vector<LowirBranchIndexBounds> result;
    for (const auto& original : lowir_index_ranges(program, body, ranges)) {
        if (original.instruction >= body.instructions.size()) continue;
        const auto& inst = body.instructions[original.instruction];
        if (inst.op != lowir::Opcode::Index || !inst.ops[1].is(lowir::ValueKind::Temp)) continue;
        const auto subject = inst.ops[1].index;
        if (subject >= body.temps.size()) continue;
        lowir::SlotId slot = lowir::kNoId;
        std::int64_t base = 0;
        const bool has_base = local_base(body, inst.ops[0], slot, base, body.temps.size() + 1);
        const auto width = lowir::storage_bytes(inst.type);
        auto append = [&](const auto& edge, bool contradictory, bool known,
                          std::int64_t lo, std::int64_t hi) {
            if (edge.subject != subject ||
                !destination_contains(body, edge.destination, original.instruction)) return;
            LowirBranchIndexBounds row;
            row.index = original;
            row.index.status = IndexRangeStatus::unknown;
            row.index.minimum_offset = row.index.maximum_offset = 0;
            row.branch = edge.branch;
            row.comparison = edge.comparison;
            row.destination = edge.destination;
            row.subject = subject;
            row.true_edge = edge.true_edge;
            row.contradictory = contradictory;
            if (!contradictory && known && has_base && slot < body.slots.size()) {
                row.index.slot = slot;
                row.index.slot_bytes = lowir::storage_bytes(body.slots[slot].type);
                if (row.index.slot_bytes) set_offsets(row.index, lo, hi, base, width);
            }
            result.push_back(std::move(row));
        };
        for (const auto& edge : signed_edges) {
            const auto& r = edge.result;
            append(edge, r.state == SignedRangeState::contradictory,
                   r.state == SignedRangeState::range,
                   r.interval.minimum, r.interval.maximum);
        }
        for (const auto& edge : unsigned_edges) {
            const auto& r = edge.result;
            std::int64_t lo = 0, hi = 0;
            const bool known = r.state == UnsignedRangeState::range &&
                subject < unsigned_widths.size() &&
                unsigned_interval_as_signed(r.interval.minimum, r.interval.maximum,
                                           unsigned_widths[subject], lo, hi);
            append(edge, r.state == UnsignedRangeState::contradictory, known, lo, hi);
        }
    }
    return result;
}

} }

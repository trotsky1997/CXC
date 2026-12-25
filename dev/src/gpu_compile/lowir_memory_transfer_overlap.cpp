#include "lowir_memory_transfer_overlap.hpp"
#include "lowir_local_address.hpp"

namespace cxc { namespace gpu_compile {

LowirTransferOverlapResult classify_lowir_transfer_overlap(
    const LowirTransferRange& source, const LowirTransferRange& destination) noexcept {
    LowirTransferOverlapResult result;
    if (source.slot == lowir::kNoId || destination.slot == lowir::kNoId)
        return result;

    result.same_slot = source.slot == destination.slot;
    if (!source.bytes || !destination.bytes)
        return result;
    if (*source.bytes == 0 || *destination.bytes == 0 || !result.same_slot) {
        result.relation = LowirTransferOverlap::disjoint;
        return result;
    }
    if (!source.offset || !destination.offset)
        return result;
    if (*source.offset == *destination.offset) {
        result.relation = *source.bytes == *destination.bytes
            ? LowirTransferOverlap::same_range
            : LowirTransferOverlap::potential_overlap;
        return result;
    }

    // Unsigned subtraction gives the exact distance between ordered signed
    // offsets, including when the distance exceeds INT64_MAX.
    const bool source_first = *source.offset < *destination.offset;
    const auto earlier = source_first ? *source.offset : *destination.offset;
    const auto later = source_first ? *destination.offset : *source.offset;
    const auto distance = static_cast<std::uint64_t>(later) -
                          static_cast<std::uint64_t>(earlier);
    const auto earlier_bytes = source_first ? *source.bytes : *destination.bytes;
    result.relation = distance < earlier_bytes
        ? LowirTransferOverlap::potential_overlap : LowirTransferOverlap::disjoint;
    return result;
}

namespace {
LowirTransferRange transfer_range(lowir::Value value, const LowirPointerOrigins& origins,
                                  const lowir::FunctionBody& body,
                                  const LowirMemoryCopyFact& copy) {
    LowirTransferRange range;
    if (copy.extent_known)
        range.bytes = copy.bytes;
    using V = lowir::ValueKind;
    if (value.is(V::Slot)) {
        if (value.index < body.slots.size())
            range.slot = value.index;
    } else if (value.is(V::Temp)) {
        bool found = false;
        for (const auto& row : origins.rows) {
            if (row.temp != value.index)
                continue;
            if (row.unknown || row.origins.size() != 1 ||
                row.origins[0].kind != PointerOriginKind::slot ||
                row.origins[0].id >= body.slots.size() ||
                (found && range.slot != row.origins[0].id)) {
                range.slot = lowir::kNoId;
                return range;
            }
            range.slot = row.origins[0].id;
            found = true;
        }
    }
    // A slot origin does not determine the interval. Derive exact offsets
    // through the same local-address decoder as the initialization report,
    // and only publish a fixed range when it fits its proven local slot.
    lowir::SlotId decoded = lowir::kNoId;
    std::int64_t offset = 0;
    if (range.slot != lowir::kNoId &&
        decode_local_slot_address(body, value, decoded, offset) &&
        decoded == range.slot && offset >= 0) {
        const auto start = static_cast<std::uint64_t>(offset);
        const auto slot_bytes = lowir_model::storage_bytes(body.slots[range.slot].type);
        if (start <= slot_bytes && (!range.bytes || *range.bytes <= slot_bytes - start))
            range.offset = offset;
    }
    return range;
}
} // namespace

std::vector<LowirMemoryTransferOverlap> observe_lowir_memory_transfer_overlaps(
    const lowir::FunctionBody& body, const LowirPointerOrigins& origins) {
    std::vector<LowirMemoryTransferOverlap> result;
    for (const auto& copy : lowir_memory_copy_facts(body, origins)) {
        if (copy.zero_init || copy.instruction >= body.instructions.size())
            continue;
        if (body.instructions[copy.instruction].op != lowir::Opcode::CopyObject)
            continue;
        LowirMemoryTransferOverlap row;
        row.instruction = copy.instruction;
        row.policy = LowirTransferPolicy::copy;
        row.source = transfer_range(copy.source, origins, body, copy);
        row.destination = transfer_range(copy.destination, origins, body, copy);
        // Keep root identity if known, but classify only two proven local
        // intervals. Unknown offsets can include out-of-slot accesses;
        // even distinct root identities alone do not prove disjointness here.
        if (row.source.offset && row.destination.offset)
            row.overlap = classify_lowir_transfer_overlap(row.source, row.destination);
        else
            row.overlap.same_slot = row.source.slot != lowir::kNoId &&
                row.source.slot == row.destination.slot;
        result.push_back(row);
    }
    return result;
}

} } // namespace cxc::gpu_compile

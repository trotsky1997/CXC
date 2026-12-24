#include "lowir_memory_transfer_overlap.hpp"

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
                                  const LowirMemoryCopyFact& copy) {
    LowirTransferRange range;
    if (copy.extent_known)
        range.bytes = copy.bytes;
    using V = lowir::ValueKind;
    if (value.is(V::Slot)) {
        range.slot = value.index;
        if (range.slot != lowir::kNoId)
            range.offset = 0;
    } else if (value.is(V::Temp)) {
        for (const auto& row : origins.rows) {
            if (row.temp != value.index)
                continue;
            if (!row.unknown && row.origins.size() == 1 &&
                row.origins[0].kind == PointerOriginKind::slot)
                range.slot = row.origins[0].id;
            break;
        }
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
        row.source = transfer_range(copy.source, origins, copy);
        row.destination = transfer_range(copy.destination, origins, copy);
        row.overlap = classify_lowir_transfer_overlap(row.source, row.destination);
        result.push_back(row);
    }
    return result;
}

} } // namespace cxc::gpu_compile

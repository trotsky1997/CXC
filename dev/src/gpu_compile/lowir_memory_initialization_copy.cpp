#include "lowir_memory_initialization_copy.hpp"
#include "lowir_local_address.hpp"


namespace cxc { namespace gpu_compile {
namespace {

bool exclusive_local_slot(lowir::Value value, const LowirPointerOrigins& origins,
                          lowir::SlotId* slot) {
    using V = lowir::ValueKind;
    if (value.is(V::Slot)) {
        *slot = value.index;
        return true;
    }
    if (!value.is(V::Temp)) return false;
    for (const auto& row : origins.rows) {
        if (row.temp != value.index || row.unknown || row.origins.size() != 1 ||
            row.origins[0].kind != PointerOriginKind::slot) continue;
        *slot = row.origins[0].id;
        return true;
    }
    return false;
}

} // namespace

std::vector<LowirMemoryInitializationCopy> observe_lowir_memory_initialization_copies(
    const lowir::Program& program, const lowir::FunctionBody& body,
    const LowirPointerOrigins& origins, const LocalInstructionFacts& local_facts) {
    const auto copies = lowir_memory_copy_facts(body, origins);
    // As with the scalar local-access decoder, only placed instructions
    // belong to this report. A removed/unplaced copy must not contribute.
    std::vector<bool> placed(body.instructions.size());
    for (auto block : body.layout) {
        if (block >= body.blocks.size()) continue;
        auto id = body.blocks[block].first;
        while (id != lowir::kNoId && id < body.instructions.size() && !placed[id]) {
            placed[id] = true;
            if (id == body.blocks[block].last) break;
            id = body.instructions[id].next;
        }
    }
    std::vector<LowirMemoryInitializationCopy> result;
    for (const auto& copy : copies) {
        if (!copy.extent_known || copy.bytes == 0 || copy.instruction >= placed.size() ||
            !placed[copy.instruction]) continue;
        lowir::SlotId slot = lowir::kNoId, decoded = lowir::kNoId;
        std::int64_t offset = 0;
        if (!exclusive_local_slot(copy.destination, origins, &slot) || slot >= body.slots.size() ||
            !decode_local_slot_address(body, copy.destination, decoded, offset) ||
            decoded != slot || offset < 0) continue;
        const std::uint64_t slot_bytes = body.slots[slot].type.is_object()
            ? body.slots[slot].type.bytes : lowir_model::storage_bytes(body.slots[slot].type);
        const auto start = static_cast<std::uint64_t>(offset);
        // Check the complete interval without overflowing a byte-end sum.
        if (start > slot_bytes || copy.bytes > slot_bytes - start) continue;
        const auto& inst = body.instructions[copy.instruction];
        LowirMemoryInitializationCopy row;
        row.instruction = copy.instruction;
        row.location = body.location_of(inst);
        row.slot = slot;
        row.bytes = copy.bytes;
        row.zero_init = copy.zero_init;
        row.source_known = copy.zero_init || !copy.source.is(lowir::ValueKind::None);
        row.byte_offset = start;
        row.complete_slot = start == 0 && copy.bytes == slot_bytes;
        row.partial_write = !row.complete_slot;
        result.push_back(row);
    }
    // Keep the existing caller interface. Scalar Load/Store access records
    // alone cannot describe copyobj/zeroinit; both use the shared exact
    // address decoder instead.
    (void)program;
    (void)local_facts;
    return result;
}

} } // namespace cxc::gpu_compile

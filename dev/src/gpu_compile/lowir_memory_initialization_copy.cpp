#include "lowir_memory_initialization_copy.hpp"

#include <algorithm>
#include <limits>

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
    std::vector<LowirMemoryInitializationCopy> result;
    for (const auto& copy : copies) {
        if (!copy.extent_known || copy.bytes == 0 || copy.instruction >= body.instructions.size()) continue;
        lowir::SlotId slot = lowir::kNoId;
        if (!exclusive_local_slot(copy.destination, origins, &slot) || slot >= body.slots.size()) continue;

        // The local fact collection must contain a decoded access record for
        // this very instruction and local slot. This keeps the observation
        // coupled to the shared direct-local fact decoder without inferring
        // additional addressing or alias facts here.
        const auto access = std::find_if(local_facts.accesses.begin(), local_facts.accesses.end(),
            [id = copy.instruction, slot](const LowirMemoryAccessRangeInput& row) {
                return row.instruction == id && row.known_slot_base && row.slot_id == slot;
            });
        if (access == local_facts.accesses.end()) continue;

        const auto& inst = body.instructions[copy.instruction];
        LowirMemoryInitializationCopy row;
        row.instruction = copy.instruction;
        row.location = body.location_of(inst);
        row.slot = slot;
        row.bytes = copy.bytes;
        row.zero_init = copy.zero_init;
        row.source_known = copy.zero_init || !copy.source.is(lowir::ValueKind::None);
        const std::uint64_t slot_bytes = body.slots[slot].type.is_object()
            ? body.slots[slot].type.bytes : lowir_model::storage_bytes(body.slots[slot].type);
        row.byte_offset = 0; // copyobj and zeroinit destination operands denote the slot base.
        row.complete_slot = copy.bytes == slot_bytes;
        row.partial_write = copy.bytes < slot_bytes;
        // Extents larger than the local object's extent cannot establish a
        // complete in-slot initialization and are omitted as malformed or
        // unsupported representation.
        if (copy.bytes > slot_bytes || slot_bytes > std::numeric_limits<std::uint64_t>::max()) continue;
        result.push_back(row);
    }
    (void)program; // retained in the API for caller symmetry with local facts.
    return result;
}

} } // namespace cxc::gpu_compile

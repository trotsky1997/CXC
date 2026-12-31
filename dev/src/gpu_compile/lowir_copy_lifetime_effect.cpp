#include "lowir_copy_lifetime_effect.hpp"
#include "lowir_local_address.hpp"

#include <algorithm>

namespace cxc { namespace gpu_compile {
namespace {

LowirCopyLocalRange local_range(lowir::Value value,
                               const LowirPointerOrigins& origins,
                               const lowir::FunctionBody& body,
                               std::optional<std::uint64_t> bytes) {
    LowirCopyLocalRange range;
    range.bytes = bytes;
    using V = lowir::ValueKind;
    if (value.is(V::Slot)) {
        if (value.index < body.slots.size()) range.slot = value.index;
    } else if (value.is(V::Temp)) {
        // Require an exclusive origin. Multiple records for the same temp
        // are accepted only when they all identify the same slot.
        bool found = false;
        for (const auto& row : origins.rows) {
            if (row.temp != value.index) continue;
            if (row.unknown || row.origins.size() != 1 ||
                row.origins[0].kind != PointerOriginKind::slot ||
                row.origins[0].id >= body.slots.size()) {
                range.slot = lowir::kNoId;
                return range;
            }
            const auto slot = row.origins[0].id;
            if (found && range.slot != slot) {
                range.slot = lowir::kNoId;
                return range;
            }
            found = true;
            range.slot = slot;
        }
    }
    // An exclusive root is not an offset proof. Require the same root
    // through the exact local address decoder, and bounds-check any known
    // extent before publishing a byte range. Keep root identity when the
    // offset or extent cannot be proved to be in the slot.
    lowir::SlotId decoded = lowir::kNoId;
    std::int64_t offset = 0;
    if (range.slot != lowir::kNoId &&
        decode_local_slot_address(body, value, decoded, offset) &&
        decoded == range.slot && offset >= 0) {
        const auto slot_bytes = lowir_model::storage_bytes(body.slots[range.slot].type);
        const auto start = static_cast<std::uint64_t>(offset);
        if (start <= slot_bytes && (!bytes || *bytes <= slot_bytes - start))
            range.offset = start;
    }
    return range;
}

} // namespace

LowirCopyOriginMatch match_lowir_copy_local_ranges(
    const LowirCopyLocalRange& source,
    const LowirCopyLocalRange& destination) noexcept {
    LowirCopyOriginMatch match;
    if (source.slot == lowir::kNoId || destination.slot == lowir::kNoId)
        return match;
    match.same_slot = source.slot == destination.slot;
    if (!*match.same_slot) {
        match.same_range = false;
        return match;
    }
    if (source.offset && destination.offset && source.bytes && destination.bytes)
        match.same_range = *source.offset == *destination.offset &&
                           *source.bytes == *destination.bytes;
    return match;
}

std::vector<LowirCopyLifetimeEffect> observe_lowir_copy_lifetime_effects(
    const lowir::Program& program, const lowir::FunctionBody& body,
    const LowirPointerOrigins& origins, const LocalInstructionFacts& local_facts) {
    const auto copies = lowir_memory_copy_facts(body, origins);
    const auto initializations = observe_lowir_memory_initialization_copies(
        program, body, origins, local_facts);
    const auto epochs = lowir_stack_epoch_accesses(body);
    std::vector<LowirCopyLifetimeEffect> result;
    for (const auto& copy : copies) {
        if (copy.instruction >= body.instructions.size()) continue;
        LowirCopyLifetimeEffect effect;
        effect.instruction = copy.instruction;
        effect.location = body.location_of(body.instructions[copy.instruction]);
        effect.source = copy.source;
        effect.destination = copy.destination;
        effect.zero_init = copy.zero_init;
        const auto bytes = copy.extent_known
            ? std::optional<std::uint64_t>(copy.bytes) : std::nullopt;
        effect.destination_range = local_range(copy.destination, origins, body, bytes);
        if (!copy.zero_init) {
            effect.source_range = local_range(copy.source, origins, body, bytes);
            effect.origin_match = match_lowir_copy_local_ranges(
                effect.source_range, effect.destination_range);
        }
        const auto init = std::find_if(initializations.begin(), initializations.end(),
            [&copy](const LowirMemoryInitializationCopy& row) {
                return row.instruction == copy.instruction;
            });
        if (init != initializations.end()) effect.publish_initialization(*init);
        for (const auto& epoch : epochs) {
            if (epoch.instruction == copy.instruction)
                effect.stack_epoch_accesses.push_back(epoch);
        }
        result.push_back(effect);
    }
    return result;
}

} } // namespace cxc::gpu_compile

#include "lowir_mixed_atomic_accesses.hpp"

#include <map>

namespace cxc { namespace gpu_compile {
namespace {

bool same_storage(PointerOrigin a, PointerOrigin b)
{
    return a.kind == b.kind && a.id == b.id;
}

struct AddressEntry {
    lowir::TempId pointer;
    bool ambiguous;
};

struct OriginEntry {
    PointerOrigin origin;
    bool known;
};

bool atomic_reads(AtomicMemoryEffect effect)
{
    return effect == AtomicMemoryEffect::Read ||
           effect == AtomicMemoryEffect::ReadModifyWrite;
}

bool atomic_writes(AtomicMemoryEffect effect)
{
    return effect == AtomicMemoryEffect::Write ||
           effect == AtomicMemoryEffect::ReadModifyWrite;
}

struct AtomicSite {
    LowirAtomicOrderFact fact;
    PointerOrigin storage;
};

struct PlainSite {
    lowir::InstId instruction;
    PointerAccessKind access;
    PointerOrigin storage;
};

} // namespace

LowirMixedAtomicAccesses collect_lowir_mixed_atomic_accesses(
    const std::vector<LowirAtomicOrderFact>& orders,
    const std::vector<LowirAtomicAddress>& addresses,
    const LocalInstructionFacts& local,
    const LowirPointerOrigins& origins,
    std::size_t max_pairs)
{
    LowirMixedAtomicAccesses result;
    std::map<lowir::InstId, AddressEntry> address_map;
    for (const auto& address : addresses) {
        if (address.instruction == lowir::kNoId) continue;
        auto inserted = address_map.emplace(
            address.instruction, AddressEntry{address.pointer, false});
        if (!inserted.second && inserted.first->second.pointer != address.pointer)
            inserted.first->second.ambiguous = true;
    }

    std::map<lowir::TempId, OriginEntry> origin_map;
    for (const auto& row : origins.rows) {
        if (row.temp == lowir::kNoId) continue;
        OriginEntry entry{PointerOrigin{}, false};
        if (!row.unknown && !row.origins.empty()) {
            entry.origin = row.origins.front();
            entry.known = (entry.origin.kind == PointerOriginKind::slot ||
                           entry.origin.kind == PointerOriginKind::global) &&
                          entry.origin.id != lowir::kNoId;
            for (const auto& origin : row.origins)
                if (!same_storage(entry.origin, origin)) entry.known = false;
        }
        auto inserted = origin_map.emplace(row.temp, entry);
        if (!inserted.second) inserted.first->second.known = false;
    }

    auto find_origin = [&](lowir::TempId pointer) -> const OriginEntry* {
        if (pointer == lowir::kNoId) return nullptr;
        auto it = origin_map.find(pointer);
        return it != origin_map.end() && it->second.known ? &it->second : nullptr;
    };

    std::vector<AtomicSite> atomics;
    for (const auto& fact : orders) {
        if (fact.instruction == lowir::kNoId || fact.fence != AtomicFenceKind::None ||
            (!atomic_reads(fact.effect) && !atomic_writes(fact.effect))) continue;
        auto address = address_map.find(fact.instruction);
        lowir::TempId pointer = address == address_map.end() ? lowir::kNoId : address->second.pointer;
        const auto* origin = find_origin(pointer);
        if (address == address_map.end() || address->second.ambiguous || !origin) {
            result.unknown_atomic_origins.push_back({fact.instruction, pointer});
            continue;
        }
        atomics.push_back({fact, origin->origin});
    }

    std::vector<PlainSite> plains;
    for (const auto& access : local.accesses) {
        if (access.instruction == lowir::kNoId ||
            (access.access != PointerAccessKind::load && access.access != PointerAccessKind::store)) continue;
        const auto* origin = find_origin(access.address_temp);
        if (!origin) {
            result.unknown_plain_origins.push_back({access.instruction, access.address_temp});
            continue;
        }
        plains.push_back({access.instruction, access.access, origin->origin});
    }

    for (const auto& atomic : atomics) {
        for (const auto& plain : plains) {
            if (atomic.fact.instruction == plain.instruction) continue;
            if (!atomic_writes(atomic.fact.effect) && plain.access != PointerAccessKind::store) continue;
            if (result.comparisons == max_pairs) {
                result.truncated = true;
                return result;
            }
            ++result.comparisons;
            if (same_storage(atomic.storage, plain.storage))
                result.potential_pairs.push_back({atomic.fact, plain.instruction,
                                                  atomic.storage, plain.access});
        }
    }
    return result;
}

} } // namespace cxc::gpu_compile

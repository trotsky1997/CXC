#include "lowir_release_acquire_candidates.hpp"

#include <map>
#include <utility>

namespace cxc { namespace gpu_compile {
namespace {

// Permit the order spellings exposed by LowIR versions without relying on
// the numeric encoding of the enum.
template<class E> auto acq_rel(E, int) -> decltype(E::AcqRel) { return E::AcqRel; }
template<class E> auto acq_rel(E, long) -> decltype(E::AcquireRelease) { return E::AcquireRelease; }
template<class E> auto seq_cst(E, int) -> decltype(E::SeqCst) { return E::SeqCst; }
template<class E> auto seq_cst(E, long) -> decltype(E::SequentiallyConsistent) { return E::SequentiallyConsistent; }

template<class E> bool is_acquire(E order)
{
    return order == E::Acquire || order == acq_rel(order, 0) || order == seq_cst(order, 0);
}

template<class E> bool is_release(E order)
{
    return order == E::Release || order == acq_rel(order, 0) || order == seq_cst(order, 0);
}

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

struct Site {
    LowirAtomicOrderFact fact;
    PointerOrigin origin;
};

} // namespace

LowirReleaseAcquireCandidates collect_lowir_release_acquire_candidates(
    const std::vector<LowirAtomicOrderFact>& orders,
    const std::vector<LowirAtomicAddress>& addresses,
    const LowirPointerOrigins& origins,
    std::size_t max_comparisons)
{
    LowirReleaseAcquireCandidates result;
    std::map<lowir::InstId, AddressEntry> address_map;
    for (const auto& address : addresses) {
        if (address.instruction == lowir::kNoId) continue;
        auto inserted = address_map.emplace(address.instruction, AddressEntry{address.pointer, false});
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

    std::vector<Site> releases, acquires;
    for (const auto& fact : orders) {
        if (fact.instruction == lowir::kNoId || fact.fence != AtomicFenceKind::None ||
            fact.effect == AtomicMemoryEffect::Fence) continue;
        const bool reads = fact.effect == AtomicMemoryEffect::Read ||
                           fact.effect == AtomicMemoryEffect::ReadModifyWrite;
        const bool writes = fact.effect == AtomicMemoryEffect::Write ||
                            fact.effect == AtomicMemoryEffect::ReadModifyWrite;
        const bool acquire = reads && is_acquire(fact.order);
        const bool release = writes && is_release(fact.order);
        if (!acquire && !release) continue;
        auto address = address_map.find(fact.instruction);
        lowir::TempId pointer = address == address_map.end() ? lowir::kNoId : address->second.pointer;
        auto origin = origin_map.find(pointer);
        if (address == address_map.end() || address->second.ambiguous ||
            pointer == lowir::kNoId || origin == origin_map.end() || !origin->second.known) {
            result.unknown_origins.push_back({fact.instruction, pointer});
            continue;
        }
        Site site{fact, origin->second.origin};
        if (release) releases.push_back(site);
        if (acquire) acquires.push_back(site);
    }

    for (const auto& release : releases) {
        for (const auto& acquire : acquires) {
            if (release.fact.instruction == acquire.fact.instruction) continue;
            if (result.comparisons == max_comparisons) {
                result.truncated = true;
                return result;
            }
            ++result.comparisons;
            if (same_storage(release.origin, acquire.origin))
                result.potential_pairs.push_back({release.fact, acquire.fact, release.origin});
        }
    }
    return result;
}

LowirReleaseAcquireCandidates collect_lowir_release_acquire_candidates(
    const lowir::FunctionBody& body,
    const std::vector<LowirAtomicAddress>& addresses,
    const LowirPointerOrigins& origins,
    std::size_t max_comparisons)
{
    return collect_lowir_release_acquire_candidates(
        collect_lowir_atomic_order_facts(body), addresses, origins, max_comparisons);
}

} } // namespace cxc::gpu_compile

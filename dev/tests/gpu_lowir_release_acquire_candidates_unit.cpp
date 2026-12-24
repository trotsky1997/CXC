#include "gpu_compile/lowir_release_acquire_candidates.hpp"

#include <cassert>
#include <vector>

using namespace cxc::gpu_compile;

namespace {

LowirAtomicOrderFact make_fact(lowir::InstId id, lowir::MemoryOrder order,
                               AtomicMemoryEffect effect, lowir::Opcode op)
{
    LowirAtomicOrderFact fact;
    fact.instruction = id;
    fact.order = order;
    fact.effect = effect;
    fact.opcode = op;
    return fact;
}

LowirPointerOriginRow make_row(lowir::TempId temp, PointerOriginKind kind, std::uint32_t id)
{
    LowirPointerOriginRow row;
    row.temp = temp;
    row.origins.push_back({kind, id});
    return row;
}

void test_pairs_and_bounds()
{
    using O = lowir::MemoryOrder;
    using E = AtomicMemoryEffect;
    using P = lowir::Opcode;
    using K = PointerOriginKind;
    std::vector<LowirAtomicOrderFact> orders{
        make_fact(3, O::Release, E::Write, P::AtomicStore),
        make_fact(8, O::Acquire, E::Read, P::AtomicLoad),
        make_fact(9, O::Acquire, E::Read, P::AtomicLoad),
        make_fact(10, O::Relaxed, E::Read, P::AtomicLoad),
        make_fact(11, O::Acquire, E::Read, P::AtomicLoad)
    };
    auto fence = make_fact(12, O::Release, E::Fence, P::AtomicThreadFence);
    fence.fence = AtomicFenceKind::Thread;
    orders.push_back(fence);
    LowirPointerOrigins origins;
    origins.rows = {make_row(1, K::slot, 7), make_row(2, K::slot, 7),
                    make_row(3, K::global, 7), make_row(4, K::nullable, lowir::kNoId)};
    std::vector<LowirAtomicAddress> addresses{{3, 1}, {8, 2}, {9, 3}, {10, 2}, {11, 4}};
    auto result = collect_lowir_release_acquire_candidates(orders, addresses, origins, 20);
    assert(result.potential_pairs.size() == 1);
    assert(result.potential_pairs[0].release.instruction == 3);
    assert(result.potential_pairs[0].acquire.instruction == 8);
    assert(result.potential_pairs[0].storage.kind == K::slot);
    assert(result.unknown_origins.size() == 1 && result.unknown_origins[0].instruction == 11);
    assert(result.comparisons == 2 && !result.truncated);
    result = collect_lowir_release_acquire_candidates(orders, addresses, origins, 1);
    assert(result.truncated && result.comparisons == 1);
    result = collect_lowir_release_acquire_candidates(orders, addresses, origins, 0);
    assert(result.truncated && result.potential_pairs.empty());
}

void test_ambiguous_origins()
{
    using O = lowir::MemoryOrder;
    using E = AtomicMemoryEffect;
    using P = lowir::Opcode;
    using K = PointerOriginKind;
    std::vector<LowirAtomicOrderFact> orders{
        make_fact(1, O::Release, E::Write, P::AtomicStore),
        make_fact(2, O::Acquire, E::Read, P::AtomicLoad),
        make_fact(3, O::Acquire, E::Read, P::AtomicLoad),
        make_fact(4, O::Acquire, E::Read, P::AtomicLoad),
        make_fact(5, O::Acquire, E::Read, P::AtomicLoad),
        make_fact(6, O::Acquire, E::Read, P::AtomicLoad)
    };
    LowirPointerOrigins origins;
    origins.rows = {make_row(1, K::global, 5), make_row(2, K::global, 5),
                    make_row(3, K::global, 5), make_row(4, K::global, 5)};
    origins.rows[1].unknown = true;
    origins.rows[2].origins.push_back({K::slot, 5});
    origins.rows[3].origins.push_back({K::nullable, lowir::kNoId});
    std::vector<LowirAtomicAddress> addresses{{1, 1}, {2, 2}, {3, 3}, {4, 4}, {5, 1}, {5, 2}};
    auto result = collect_lowir_release_acquire_candidates(orders, addresses, origins, 100);
    assert(result.potential_pairs.empty());
    assert(result.unknown_origins.size() == 5);
    assert(!result.truncated);
}

void test_rmw_identity()
{
    using O = lowir::MemoryOrder;
    using E = AtomicMemoryEffect;
    using P = lowir::Opcode;
    using K = PointerOriginKind;
    std::vector<LowirAtomicOrderFact> orders{
        make_fact(0, O::Release, E::Write, P::AtomicStore),
        make_fact(1, O::Release, E::ReadModifyWrite, P::AtomicExchange),
        make_fact(2, O::Acquire, E::ReadModifyWrite, P::AtomicCompareExchange)
    };
    LowirPointerOrigins origins;
    origins.rows = {make_row(0, K::slot, 0)};
    std::vector<LowirAtomicAddress> addresses{{0, 0}, {1, 0}, {2, 0}};
    auto result = collect_lowir_release_acquire_candidates(orders, addresses, origins, 10);
    assert(result.potential_pairs.size() == 2);
    assert(result.potential_pairs[0].release.instruction == 0);
    assert(result.potential_pairs[1].release.instruction == 1);
    assert(result.potential_pairs[1].acquire.opcode == P::AtomicCompareExchange);
}

} // namespace

int main()
{
    test_pairs_and_bounds();
    test_ambiguous_origins();
    test_rmw_identity();
}

#include "gpu_compile/lowir_mixed_atomic_accesses.hpp"

#include <cassert>
#include <vector>

using namespace cxc::gpu_compile;

namespace {

LowirAtomicOrderFact make_atomic(lowir::InstId id, AtomicMemoryEffect effect,
                                 lowir::Opcode opcode, lowir::MemoryOrder order)
{
    LowirAtomicOrderFact fact;
    fact.instruction = id;
    fact.effect = effect;
    fact.opcode = opcode;
    fact.order = order;
    return fact;
}

LowirPointerOriginRow make_origin(lowir::TempId temp, PointerOriginKind kind, std::uint32_t id)
{
    LowirPointerOriginRow row;
    row.temp = temp;
    row.origins.push_back({kind, id});
    return row;
}

LowirMemoryAccessRangeInput make_plain(lowir::InstId id, lowir::TempId pointer, PointerAccessKind kind)
{
    LowirMemoryAccessRangeInput access;
    access.instruction = id;
    access.address_temp = pointer;
    access.access = kind;
    return access;
}

void test_global_slot_and_read_read()
{
    using E = AtomicMemoryEffect;
    using P = lowir::Opcode;
    using O = lowir::MemoryOrder;
    using K = PointerOriginKind;
    using A = PointerAccessKind;
    std::vector<LowirAtomicOrderFact> orders{
        make_atomic(1, E::Read, P::AtomicLoad, O::Acquire),
        make_atomic(2, E::Write, P::AtomicStore, O::Release),
        make_atomic(3, E::ReadModifyWrite, P::AtomicExchange, O::Relaxed)
    };
    auto fence = make_atomic(4, E::Fence, P::AtomicThreadFence, O::Release);
    fence.fence = AtomicFenceKind::Thread;
    orders.push_back(fence);
    LowirPointerOrigins origins;
    origins.rows = {make_origin(10, K::global, 7), make_origin(11, K::slot, 7),
                    make_origin(12, K::global, 7), make_origin(13, K::slot, 7)};
    std::vector<LowirAtomicAddress> addresses{{1, 10}, {2, 11}, {3, 10}};
    LocalInstructionFacts local;
    local.accesses = {make_plain(5, 12, A::load), make_plain(6, 12, A::store),
                      make_plain(7, 13, A::load), make_plain(8, 13, A::store)};
    auto result = collect_lowir_mixed_atomic_accesses(orders, addresses, local, origins, 100);
    assert(!result.truncated && result.comparisons == 10);
    assert(result.potential_pairs.size() == 5);
    assert(result.unknown_atomic_origins.empty() && result.unknown_plain_origins.empty());
    const auto& pairs = result.potential_pairs;
    assert(pairs[0].atomic.instruction == 1 && pairs[0].plain_instruction == 6);
    assert(pairs[0].storage.kind == K::global && pairs[0].storage.id == 7);
    assert(pairs[0].atomic.order == O::Acquire && pairs[0].atomic.effect == E::Read);
    assert(pairs[0].plain_access == A::store);
    assert(pairs[1].atomic.instruction == 2 && pairs[1].plain_instruction == 7);
    assert(pairs[1].storage.kind == K::slot && pairs[1].plain_access == A::load);
    assert(pairs[2].atomic.instruction == 2 && pairs[2].plain_instruction == 8);
    assert(pairs[3].atomic.instruction == 3 && pairs[3].plain_instruction == 5);
    assert(pairs[4].atomic.effect == E::ReadModifyWrite && pairs[4].plain_instruction == 6);
}

void test_unknown_origins()
{
    using E = AtomicMemoryEffect;
    using P = lowir::Opcode;
    using O = lowir::MemoryOrder;
    using K = PointerOriginKind;
    using A = PointerAccessKind;
    std::vector<LowirAtomicOrderFact> orders;
    for (lowir::InstId id = 1; id <= 6; ++id)
        orders.push_back(make_atomic(id, E::Write, P::AtomicStore, O::Relaxed));
    LowirPointerOrigins origins;
    origins.rows = {make_origin(10, K::global, 4), make_origin(11, K::nullable, lowir::kNoId),
                    make_origin(12, K::slot, 4), make_origin(13, K::global, lowir::kNoId),
                    make_origin(14, K::global, 4), make_origin(15, K::global, 4)};
    origins.rows[2].origins.push_back({K::global, 4});
    origins.rows[4].unknown = true;
    origins.rows[5].origins.push_back({K::nullable, lowir::kNoId});
    std::vector<LowirAtomicAddress> addresses{{1, 10}, {2, 11}, {3, 12}, {4, 13},
                                             {5, 10}, {5, 14}};
    LocalInstructionFacts local;
    local.accesses = {make_plain(20, 10, A::store), make_plain(21, 11, A::load),
                      make_plain(22, 12, A::store), make_plain(23, 14, A::load),
                      make_plain(24, 15, A::store), make_plain(25, lowir::kNoId, A::load)};
    auto result = collect_lowir_mixed_atomic_accesses(orders, addresses, local, origins, 10);
    assert(result.potential_pairs.size() == 1 && result.comparisons == 1);
    assert(result.unknown_atomic_origins.size() == 5);
    assert(result.unknown_atomic_origins.back().instruction == 6);
    assert(result.unknown_atomic_origins.back().pointer == lowir::kNoId);
    assert(result.unknown_plain_origins.size() == 5);
    assert(!result.truncated);
}

void test_limits_and_duplicate_rows()
{
    using E = AtomicMemoryEffect;
    using P = lowir::Opcode;
    using O = lowir::MemoryOrder;
    using K = PointerOriginKind;
    using A = PointerAccessKind;
    std::vector<LowirAtomicOrderFact> orders{make_atomic(1, E::Write, P::AtomicStore, O::Relaxed)};
    LowirPointerOrigins origins;
    origins.rows = {make_origin(10, K::global, 1), make_origin(11, K::global, 2),
                    make_origin(12, K::global, 1), make_origin(12, K::global, 1)};
    std::vector<LowirAtomicAddress> addresses{{1, 10}, {1, 10}};
    LocalInstructionFacts local;
    local.accesses = {make_plain(2, 11, A::load), make_plain(3, 10, A::load),
                      make_plain(4, 12, A::store)};
    auto result = collect_lowir_mixed_atomic_accesses(orders, addresses, local, origins, 0);
    assert(result.truncated && result.comparisons == 0 && result.potential_pairs.empty());
    assert(result.unknown_plain_origins.size() == 1);
    result = collect_lowir_mixed_atomic_accesses(orders, addresses, local, origins, 1);
    assert(result.truncated && result.comparisons == 1 && result.potential_pairs.empty());
    result = collect_lowir_mixed_atomic_accesses(orders, addresses, local, origins, 2);
    assert(!result.truncated && result.comparisons == 2 && result.potential_pairs.size() == 1);
}

void test_read_only_and_fence_at_zero_limit()
{
    auto read = make_atomic(1, AtomicMemoryEffect::Read, lowir::Opcode::AtomicLoad,
                            lowir::MemoryOrder::Relaxed);
    auto fence = make_atomic(2, AtomicMemoryEffect::Fence, lowir::Opcode::AtomicThreadFence,
                             lowir::MemoryOrder::Release);
    fence.fence = AtomicFenceKind::Thread;
    LowirPointerOrigins origins;
    origins.rows = {make_origin(0, PointerOriginKind::slot, 0)};
    LocalInstructionFacts local;
    local.accesses = {make_plain(3, 0, PointerAccessKind::load)};
    auto result = collect_lowir_mixed_atomic_accesses({read, fence}, {{1, 0}}, local, origins, 0);
    assert(result.potential_pairs.empty() && result.comparisons == 0 && !result.truncated);
    assert(result.unknown_atomic_origins.empty());
}

} // namespace

int main()
{
    test_global_slot_and_read_read();
    test_unknown_origins();
    test_limits_and_duplicate_rows();
    test_read_only_and_fence_at_zero_limit();
}

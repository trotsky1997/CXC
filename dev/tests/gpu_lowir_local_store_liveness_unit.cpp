#include "gpu_compile/lowir_local_store_liveness.hpp"
#include <cassert>

using namespace cxc::gpu_compile;

namespace {

LowirPointerOrigins make_origins() {
    LowirPointerOrigins origins;
    LowirPointerOriginRow row;
    row.temp = 10;
    row.origins.push_back({PointerOriginKind::slot, 3});
    origins.rows.push_back(row);
    return origins;
}

LowirMemoryAccessRangeInput access(lowir::InstId id, PointerAccessKind kind) {
    LowirMemoryAccessRangeInput a;
    a.instruction = id;
    a.address_temp = 10;
    a.access = kind;
    a.known_slot_base = true;
    a.slot_id = 3;
    a.offset_known = true;
    a.byte_offset = 0;
    a.width_known = true;
    a.access_width_bytes = 4;
    a.slot_size_known = true;
    a.slot_size_bytes = 8;
    return a;
}

void consecutive_stores() {
    LocalInstructionFacts facts;
    facts.accesses = {access(7, PointerAccessKind::store),
                      access(2, PointerAccessKind::store)};
    const auto result = observe_local_store_liveness(make_origins(), facts, {{0, {7, 2}}});
    assert(result.stores.size() == 2);
    assert(result.stores[0].store == 7 && result.stores[0].overwritten_by == 2);
    assert(result.stores[1].overwritten_by == lowir::kNoId);
    assert(result.unsupported.empty());
}

void read_and_call_barriers() {
    LocalInstructionFacts facts;
    facts.accesses = {access(1, PointerAccessKind::store),
                      access(2, PointerAccessKind::load),
                      access(3, PointerAccessKind::store),
                      access(5, PointerAccessKind::store)};
    LocalCallEffect call;
    call.instruction = 4;
    facts.calls.push_back(call);
    const auto result = observe_local_store_liveness(make_origins(), facts, {{0, {1, 2, 3, 4, 5}}});
    assert(result.stores.size() == 3);
    for (const auto& store : result.stores) assert(store.overwritten_by == lowir::kNoId);
    assert(result.unsupported.size() == 1 && result.unsupported[0] == 4);
}

void width_identity_and_bounds() {
    LocalInstructionFacts facts;
    facts.accesses = {access(1, PointerAccessKind::store),
                      access(2, PointerAccessKind::store),
                      access(3, PointerAccessKind::store)};
    facts.accesses[1].access_width_bytes = 2;
    facts.accesses[2].byte_offset = 7;
    const auto result = observe_local_store_liveness(make_origins(), facts, {{0, {1, 2, 3}}});
    for (const auto& store : result.stores) assert(store.overwritten_by == lowir::kNoId);
    assert(result.unsupported.size() == 1 && result.unsupported[0] == 3);

    auto origins = make_origins();
    origins.rows[0].origins.push_back({PointerOriginKind::nullable, lowir::kNoId});
    const auto ambiguous = observe_local_store_liveness(origins, facts, {{0, {1, 2, 3}}});
    assert(ambiguous.unsupported.size() == 3);
}

void block_and_escape_boundaries() {
    LocalInstructionFacts facts;
    facts.accesses = {access(1, PointerAccessKind::store),
                      access(2, PointerAccessKind::store),
                      access(4, PointerAccessKind::store)};
    LocalReturnEscape escape;
    escape.instruction = 3;
    facts.return_escapes.push_back(escape);
    const auto result = observe_local_store_liveness(make_origins(), facts,
        {{0, {1}}, {1, {2, 3, 4}}});
    for (const auto& store : result.stores) assert(store.overwritten_by == lowir::kNoId);
    assert(result.unsupported.size() == 1 && result.unsupported[0] == 3);
}

} // namespace

int main() {
    consecutive_stores();
    read_and_call_barriers();
    width_identity_and_bounds();
    block_and_escape_boundaries();
}

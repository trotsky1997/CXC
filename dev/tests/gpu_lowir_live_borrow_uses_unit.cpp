#include "gpu_compile/lowir_live_borrow_uses.hpp"
#include "gpu_compile/live_alias_batch.hpp"

#include <cassert>
#include <vector>

using namespace cxc::gpu_compile;

namespace {

// Construct the instruction chain directly so the analysis can be tested
// independently of parsing, device selection, and compiler lowering.
struct Fixture {
    lowir::FunctionBody body;
    LowirLiveness live;
    LowirPointerOrigins origins;
    LocalInstructionFacts facts;
    std::vector<LiveBorrowBlock> blocks;

    Fixture() {
        body.temps.resize(3);
        body.temps[0].type = body.pointer_type();
        body.temps[1].type = body.pointer_type();
        body.slots.resize(2);
        body.blocks.resize(1);
        body.instructions.resize(3);
        body.layout.push_back(0);
        body.blocks[0].first = 0;
        body.blocks[0].last = 2;
        body.instructions[0].next = 1;
        body.instructions[1].next = 2;
        body.instructions[2].next = lowir::kNoId;
        live.block_ids = {0};
        live.live_in = {{}};
        live.live_out = {{}};
        origins.rows = {
            {0, false, {{PointerOriginKind::slot, 0}}},
            {1, false, {{PointerOriginKind::slot, 1}}}
        };
        LiveBorrowBlock block;
        block.block = 0;
        block.instructions.resize(3);
        for (lowir::InstId i = 0; i < 3; ++i) {
            block.instructions[i].instruction = i;
            block.instructions[i].decoded = true;
        }
        block.instructions[0].definitions = {0, 1};
        block.instructions[1].writes = {{LiveWriteKind::slot, 0, lowir::kNoId}};
        block.instructions[2].uses = {0, 1};
        blocks.push_back(block);
    }

    LowirLiveBorrowUses run() const {
        return analyze_lowir_live_borrow_uses(body, live, origins, facts, blocks);
    }
};

// Actual CPU pair planner must retain the exact prefix, even when the
// cap bisects one pointer's candidates or is exhausted before its row.
void bounded_pair_prefix() {
    std::vector<LiveAliasPointer> pointers(2);
    for (auto& pointer : pointers) {
        pointer.point=7;pointer.origin=4;pointer.liveness=kAliasLiveAcross;
    }
    std::vector<LiveAliasEffect> effects(2);
    for (auto& effect : effects) {
        effect.point=7;effect.origin=4;effect.kind=AliasEffectKind::local_write;
    }
    for (std::uint64_t cap=0;cap<=5;++cap) {
        const auto result=evaluate_live_alias_batch(pointers,effects,Device::cpu,cap);
        assert(result && result.used==Device::cpu && result.value.total_candidates==4);
        const auto expected=cap<4?cap:4;
        assert(result.value.candidates.size()==expected && result.value.truncated==(cap<4));
        for (std::uint64_t i=0;i<expected;++i) {
            assert(result.value.candidates[i].pointer_index==i/2);
            assert(result.value.candidates[i].effect_index==i%2);
        }
    }
}

void direct_write_reports_only_related_live_pointer() {
    Fixture f;
    const auto result = f.run();
    assert(result.status == LiveBorrowStatus::complete);
    assert(result.rows.size() == 1);
    assert(result.rows[0].temporary == 0);
    assert(result.rows[0].slot == 0);
    assert(result.rows[0].instruction == 1);
    assert(result.rows[0].reason == LiveAliasReason::local_write);
}

void dead_pointer_is_not_reported() {
    Fixture f;
    f.blocks[0].instructions[2].uses = {1};
    const auto result = f.run();
    assert(result.status == LiveBorrowStatus::complete);
    assert(result.rows.empty());
}

void pointer_write_uses_origins() {
    Fixture f;
    f.blocks[0].instructions[1].writes = {{LiveWriteKind::pointer, lowir::kNoId, 1}};
    const auto result = f.run();
    assert(result.status == LiveBorrowStatus::complete);
    assert(result.rows.size() == 1);
    assert(result.rows[0].temporary == 1 && result.rows[0].slot == 1);
}

void unknown_call_preserves_uncertainty() {
    Fixture f;
    f.blocks[0].instructions[1].writes.clear();
    f.blocks[0].instructions[1].call = true;
    f.facts.calls.push_back({1, lowir::kNoId, false, true, true, true, false});
    const auto result = f.run();
    assert(result.status == LiveBorrowStatus::complete);
    assert(result.rows.size() == 2);
    assert(result.rows[0].reason == LiveAliasReason::unknown_call);
    assert(result.rows[1].reason == LiveAliasReason::unknown_call);
}

void known_read_only_call_does_not_invalidate() {
    Fixture f;
    f.blocks[0].instructions[1].writes.clear();
    f.blocks[0].instructions[1].call = true;
    f.facts.calls.push_back({1, lowir::kNoId, true, true, false, false, false});
    const auto result = f.run();
    assert(result.status == LiveBorrowStatus::complete);
    assert(result.rows.empty());
}

void unknown_origin_is_conservative() {
    Fixture f;
    f.origins.rows[0].unknown = true;
    f.blocks[0].instructions[1].writes = {{LiveWriteKind::slot, 1, lowir::kNoId}};
    const auto result = f.run();
    assert(result.status == LiveBorrowStatus::complete);
    assert(result.rows.size() == 2);
    assert(result.rows[0].temporary == 0 && result.rows[0].slot == 1);
    assert(result.rows[0].reason == LiveAliasReason::uncertain_write);
}

void live_out_carries_alias_across_block_boundary() {
    Fixture f;
    f.blocks[0].instructions[2].uses.clear();
    f.live.live_out[0] = {0};
    const auto result = f.run();
    assert(result.status == LiveBorrowStatus::complete);
    assert(result.rows.size() == 1 && result.rows[0].temporary == 0);
}

void newly_defined_pointer_is_not_live_before_write() {
    Fixture f;
    f.blocks[0].instructions[0].definitions = {1};
    f.blocks[0].instructions[1].definitions = {0};
    const auto result = f.run();
    assert(result.status == LiveBorrowStatus::complete);
    assert(result.rows.empty());
}

void incomplete_view_is_rejected() {
    Fixture f;
    f.blocks[0].instructions.pop_back();
    assert(f.run().status == LiveBorrowStatus::invalid_input);
    f = Fixture{};
    f.blocks[0].instructions[1].decoded = false;
    const auto result = f.run();
    assert(result.status == LiveBorrowStatus::unsupported_instruction);
    assert(result.rows.empty());
}

} // namespace

int main() {
    bounded_pair_prefix();
    direct_write_reports_only_related_live_pointer();
    dead_pointer_is_not_reported();
    pointer_write_uses_origins();
    unknown_call_preserves_uncertainty();
    known_read_only_call_does_not_invalidate();
    unknown_origin_is_conservative();
    live_out_carries_alias_across_block_boundary();
    newly_defined_pointer_is_not_live_before_write();
    incomplete_view_is_rejected();
}

#include "gpu_compile/live_alias_batch.hpp"

#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace cxc::gpu_compile;

#define REQUIRE(expr) do { if (!(expr)) { \
    std::fprintf(stderr, "Failure at %s:%d: %s\n", __FILE__, __LINE__, #expr); \
    std::abort(); \
} } while (false)

static void compare_results(const LiveAliasBatchResult& a, const LiveAliasBatchResult& b) {
    REQUIRE(a.total_candidates == b.total_candidates);
    REQUIRE(a.truncated == b.truncated);
    REQUIRE(a.candidates.size() == b.candidates.size());
    for (std::size_t i = 0; i < a.candidates.size(); ++i) {
        const auto& x = a.candidates[i];
        const auto& y = b.candidates[i];
        REQUIRE(x.pointer_index == y.pointer_index);
        REQUIRE(x.effect_index == y.effect_index);
        REQUIRE(x.pointer.temporary == y.pointer.temporary);
        REQUIRE(x.pointer.source.file == y.pointer.source.file);
        REQUIRE(x.effect.source.instruction == y.effect.source.instruction);
        REQUIRE(x.effect.source.byte_offset == y.effect.source.byte_offset);
    }
}

int main() {
    const auto unknown = kUnknownAliasOrigin;
    std::vector<LiveAliasPointer> pointers(4);
    pointers[0].point = 7;
    pointers[0].temporary = 31;
    pointers[0].origin = 4;
    pointers[0].liveness = kAliasLiveAcross;
    pointers[0].source.file = "sample.cx";
    pointers[0].source.instruction = 12;
    pointers[1] = pointers[0];
    pointers[1].temporary = 32;
    pointers[1].origin = unknown;
    pointers[2] = pointers[0];
    pointers[2].temporary = 33;
    pointers[2].liveness = 0;
    pointers[3] = pointers[0];
    pointers[3].point = 8;

    std::vector<LiveAliasEffect> effects(7);
    for (auto& e : effects) e.point = 7;
    effects[0].kind = AliasEffectKind::local_write;
    effects[0].origin = 4;
    effects[0].source.instruction = 20;
    effects[0].source.byte_offset = 123;
    effects[1].kind = AliasEffectKind::local_write;
    effects[1].origin = 5;
    effects[2].kind = AliasEffectKind::uncertain_write;
    effects[2].origin = 99;
    effects[3].kind = AliasEffectKind::call_write;
    effects[3].origin = 5;
    effects[4].kind = AliasEffectKind::unknown_call;
    effects[5].kind = AliasEffectKind::none;
    effects[6].point = 8;
    effects[6].kind = AliasEffectKind::local_write;
    effects[6].origin = unknown;

    auto full = evaluate_live_alias_batch(pointers, effects, Device::cpu, 100);
    REQUIRE(full);
    REQUIRE(full.used == Device::cpu);
    REQUIRE(full.value.total_candidates == 9);
    REQUIRE(!full.value.truncated);
    const std::uint32_t expected[][2] = {
        {0,0}, {0,2}, {0,4}, {1,0}, {1,1}, {1,2}, {1,3}, {1,4}, {3,6}
    };
    REQUIRE(full.value.candidates.size() == 9);
    for (std::size_t i = 0; i < 9; ++i) {
        REQUIRE(full.value.candidates[i].pointer_index == expected[i][0]);
        REQUIRE(full.value.candidates[i].effect_index == expected[i][1]);
    }
    REQUIRE(full.value.candidates[0].pointer.source.file == "sample.cx");
    REQUIRE(full.value.candidates[0].effect.source.instruction == 20);
    REQUIRE(full.value.candidates[0].effect.source.byte_offset == 123);
    auto bounded = evaluate_live_alias_batch(pointers, effects, Device::cpu, 4);
    REQUIRE(bounded);
    REQUIRE(bounded.value.total_candidates == 9);
    REQUIRE(bounded.value.truncated);
    REQUIRE(bounded.value.candidates.size() == 4);
    for (std::size_t i = 0; i < 4; ++i) {
        REQUIRE(bounded.value.candidates[i].pointer_index == expected[i][0]);
        REQUIRE(bounded.value.candidates[i].effect_index == expected[i][1]);
    }
    auto zero = evaluate_live_alias_batch(pointers, effects, Device::cpu, 0);
    REQUIRE(zero && zero.value.truncated && zero.value.candidates.empty());
    REQUIRE(zero.value.total_candidates == 9);
    auto empty = evaluate_live_alias_batch({}, {}, Device::cpu, 10);
    REQUIRE(empty && !empty.value.truncated && empty.value.total_candidates == 0);
    auto bad_pointers = pointers;
    bad_pointers[0].liveness = 2;
    REQUIRE(!evaluate_live_alias_batch(bad_pointers, effects, Device::cpu, 1));
    auto bad_effects = effects;
    bad_effects[0].kind = static_cast<AliasEffectKind>(255);
    REQUIRE(!evaluate_live_alias_batch(pointers, bad_effects, Device::cpu, 1));
    auto automatic = evaluate_live_alias_batch(pointers, effects, Device::automatic, 100);
    REQUIRE(automatic);
    compare_results(full.value, automatic.value);
    if (live_alias_gpu_available()) {
        auto gpu = evaluate_live_alias_batch(pointers, effects, Device::gpu, 100);
        REQUIRE(gpu && gpu.used == Device::gpu);
        compare_results(full.value, gpu.value);
        auto gpu_bounded = evaluate_live_alias_batch(pointers, effects, Device::gpu, 4);
        REQUIRE(gpu_bounded);
        compare_results(bounded.value, gpu_bounded.value);
        auto gpu_zero = evaluate_live_alias_batch(pointers, effects, Device::gpu, 0);
        REQUIRE(gpu_zero);
        compare_results(zero.value, gpu_zero.value);
    } else {
        REQUIRE(!evaluate_live_alias_batch(pointers, effects, Device::gpu, 100));
        REQUIRE(automatic.used == Device::cpu);
    }
    return 0;
}

#include "../src/gpu_compile/dominators.hpp"

#include <cassert>
#include <cstdint>
#include <vector>

using namespace cxc::gpu_compile;

static bool has(const DominatorResult& r, std::uint32_t node, std::uint32_t candidate) {
    return (r.dominator_bits[static_cast<std::size_t>(node) * r.words_per_row + candidate / 64u]
            & (std::uint64_t(1) << (candidate % 64u))) != 0;
}

int main() {
    // 0 branches to 1 and 2, which join at 3; 3 loops to itself and exits to 4.
    // Node 5 is disconnected. Incoming-edge CSR rows are nodes 0 through 5.
    const std::vector<std::uint32_t> offsets{0, 0, 1, 1, 3, 4, 4};
    const std::vector<std::uint32_t> pred{0, 0, 1, 2};
    const std::vector<std::uint32_t> root{0};
    auto r = dominators(offsets, pred, root, Device::cpu);
    assert(r);
    assert(r.value.reachable[0] && r.value.reachable[1] && r.value.reachable[2]);
    assert(r.value.reachable[3] && r.value.reachable[4] && !r.value.reachable[5]);
    assert(has(r.value, 0, 0));
    assert(has(r.value, 1, 0) && has(r.value, 1, 1));
    assert(has(r.value, 2, 0) && has(r.value, 2, 2));
    assert(has(r.value, 3, 0) && !has(r.value, 3, 1) && !has(r.value, 3, 2));
    assert(has(r.value, 3, 3)); // self-loop does not alter dominance
    assert(has(r.value, 4, 0) && has(r.value, 4, 3) && has(r.value, 4, 4));
    assert(has(r.value, 5, 5) && !has(r.value, 5, 0));
    assert(r.value.immediate_dominator[0] == DominatorResult::kNoImmediateDominator);
    assert(r.value.immediate_dominator[1] == 0);
    assert(r.value.immediate_dominator[2] == 0);
    assert(r.value.immediate_dominator[3] == 0);
    assert(r.value.immediate_dominator[4] == 3);
    assert(r.value.immediate_dominator[5] == DominatorResult::kNoImmediateDominator);

    // Automatic/GPU selection follows reachability's dispatcher semantics.
    auto auto_result = dominators(offsets, pred, root, Device::automatic);
    assert(auto_result);
    assert(auto_result.value.dominators == r.value.dominators);
    return 0;
}

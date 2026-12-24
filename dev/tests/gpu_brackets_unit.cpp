#include "../src/gpu_compile/brackets.hpp"
#include <cassert>
#include <cstdint>
#include <vector>
using namespace cxc::gpu_compile;

static BracketBatch sample() {
    return {{0, 6, 9, 9, 10}, {
        {Delimiter::paren, BracketSide::open, 10}, {Delimiter::square, BracketSide::open, 11},
        {Delimiter::square, BracketSide::close, 12}, {Delimiter::paren, BracketSide::close, 13},
        {Delimiter::brace, BracketSide::open, 14}, {Delimiter::brace, BracketSide::close, 15},
        {Delimiter::paren, BracketSide::open, 30}, {Delimiter::square, BracketSide::close, 31},
        {Delimiter::brace, BracketSide::close, 32}, {Delimiter::brace, BracketSide::open, 100}}};
}
static void expect_groups(Device device) {
    const auto out = match_brackets(sample(), device);
    assert(out && out.value.match_indices.size() == 10);
    assert((out.value.match_indices == std::vector<std::uint32_t>{3,2,1,0,5,4,UINT32_MAX,UINT32_MAX,UINT32_MAX,UINT32_MAX}));
    assert(out.value.issues.size() == 3);
    assert(out.value.issues[0].kind == BracketIssueKind::mismatched_close && out.value.issues[0].source_offset == 31);
    assert(out.value.issues[1].kind == BracketIssueKind::unmatched_close && out.value.issues[1].source_offset == 32);
    assert(out.value.issues[2].kind == BracketIssueKind::unmatched_open && out.value.issues[2].group_index == 3);
    assert(out.value.issues[2].source_offset == 100);
    if (device != Device::automatic) assert(out.used == device);
}
static void expect_deep(Device device) {
    BracketBatch batch; batch.group_offsets = {0, 600};
    for (std::uint32_t i = 0; i < 300; ++i) batch.tokens.push_back({Delimiter::paren, BracketSide::open, i});
    for (std::uint32_t i = 300; i < 600; ++i) batch.tokens.push_back({Delimiter::paren, BracketSide::close, i});
    const auto out = match_brackets(batch, device);
    assert(out && out.value.issues.empty());
    assert(out.value.match_indices[0] == 599 && out.value.match_indices[299] == 300);
}
int main() {
    expect_groups(Device::cpu); expect_groups(Device::automatic);
    expect_deep(Device::cpu); expect_deep(Device::automatic);
    const auto empty = match_brackets({{0, 0, 0}, {}}, Device::cpu);
    assert(empty && empty.value.issues.empty() && empty.value.match_indices.empty());
    assert(!brackets_cpu({{}, {}}));
    assert(!brackets_cpu({{0, 1}, {}}));
    auto malformed = sample(); malformed.group_offsets[1] = 10; assert(!brackets_cpu(malformed));
    malformed = sample(); malformed.tokens[0].delimiter = static_cast<Delimiter>(9); assert(!brackets_cpu(malformed));
#ifdef CXC_GPU_CUDA
    expect_groups(Device::gpu); expect_deep(Device::gpu);
#else
    const auto explicit_gpu = match_brackets(sample(), Device::gpu);
    assert(!explicit_gpu && explicit_gpu.used == Device::gpu);
#endif
}

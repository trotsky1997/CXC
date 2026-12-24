#include "../src/gpu_compile/relocation.hpp"
#include <cassert>
#include <cstdint>
#include <limits>
#include <vector>
using namespace cxc::gpu_compile;

static void expect_patches(Device device) {
    const std::vector<RelocationInput> inputs{
        {0x1010, 12, -4, RelocationKind::signed_pc_relative32},
        {UINT64_C(0x1122334455667788), 0, 0, RelocationKind::absolute64},
        {0x1000, 8, -4, RelocationKind::signed_pc_relative32}};
    const auto out = relocate(inputs, 16, device, 0x1000);
    assert(out && out.value.patches.size() == 3);
    assert((out.value.input_indices == std::vector<std::uint32_t>{1, 2, 0}));
    assert(out.value.patches[0].offset == 0 && out.value.patches[0].size == 8);
    assert(out.value.patches[1].offset == 8 && out.value.patches[1].size == 4);
    assert(out.value.patches[2].offset == 12 && out.value.patches[2].size == 4);
    std::vector<std::uint8_t> section(16, 0xaa); std::string error;
    assert(apply_relocation_patches(section, out.value, error));
    assert((section == std::vector<std::uint8_t>{0x88,0x77,0x66,0x55,0x44,0x33,0x22,0x11,0xf4,0xff,0xff,0xff,0,0,0,0}));
    if (device != Device::automatic) assert(out.used == device);
}
static void expect_pc64(Device device) {
    const std::vector<RelocationInput> inputs{
        {UINT64_C(0x10000001010),16,0,RelocationKind::pc_relative64},
        {UINT64_C(0x1122334455667788),8,0,RelocationKind::absolute64},
        {16,0,0,RelocationKind::pc_relative64}};
    const auto result=relocate(inputs,24,device,0x1000);
    assert(result && result.value.patches.size()==3);
    assert((result.value.input_indices==std::vector<std::uint32_t>{2,1,0}));
    for(const auto& patch:result.value.patches) assert(patch.size==8);
    std::vector<std::uint8_t> section(24,0xaa); std::string error;
    assert(apply_relocation_patches(section,result.value,error));
    assert((section==std::vector<std::uint8_t>{
        0x10,0xf0,0xff,0xff,0xff,0xff,0xff,0xff,
        0x88,0x77,0x66,0x55,0x44,0x33,0x22,0x11,
        0,0,0,0,0,1,0,0}));
    if(device!=Device::automatic) assert(result.used==device);
}
int main() {
    expect_patches(Device::cpu); expect_patches(Device::automatic);
    expect_pc64(Device::cpu); expect_pc64(Device::automatic);
    assert(!relocate_cpu({{16,0,0,RelocationKind::pc_relative64}},7));
    assert(!relocate_cpu({{16,8,0,RelocationKind::pc_relative64}},16,UINT64_MAX));
    const auto min_addend = relocate_cpu({{UINT64_C(0x8000000000000000), 0, INT64_MIN, RelocationKind::absolute64}}, 8);
    assert(min_addend && min_addend.value.patches[0].bytes[7] == 0);
    const auto positive = relocate_cpu({{2147483647, 0, 0, RelocationKind::signed_pc_relative32}}, 4);
    assert(positive && positive.value.patches[0].bytes[3] == 0x7f);
    const auto negative = relocate_cpu({{0, 0, 0, RelocationKind::signed_pc_relative32}}, 4, UINT64_C(2147483648));
    assert(negative && negative.value.patches[0].bytes[3] == 0x80);
    assert(!relocate_cpu({{2147483648, 0, 0, RelocationKind::signed_pc_relative32}}, 4));
    assert(!relocate_cpu({{0, 0, 0, RelocationKind::signed_pc_relative32}}, 4, UINT64_C(2147483649)));
    assert(!relocate_cpu({{0, 0, -1, RelocationKind::absolute64}}, 8));
    assert(!relocate_cpu({{UINT64_MAX, 0, 1, RelocationKind::absolute64}}, 8));
    assert(!relocate_cpu({{0, 8, 0, RelocationKind::signed_pc_relative32}}, 16, UINT64_MAX));
    assert(!relocate_cpu({{0, 0, 0, RelocationKind::absolute64}}, 7));
    assert(!relocate_cpu({{0, 0, 0, RelocationKind::absolute64}, {0, 4, 0, RelocationKind::signed_pc_relative32}}, 12));
    assert(!relocate_cpu({{0, 0, 0, static_cast<RelocationKind>(99)}}, 8));
    auto malformed = relocate_cpu({{1, 0, 0, RelocationKind::absolute64}}, 8).value;
    malformed.patches.push_back(malformed.patches.front());
    std::vector<std::uint8_t> unchanged(8, 0xcc); std::string error;
    assert(!apply_relocation_patches(unchanged, malformed, error));
    assert((unchanged == std::vector<std::uint8_t>(8, 0xcc)));
#ifdef CXC_GPU_CUDA
    expect_patches(Device::gpu);
    expect_pc64(Device::gpu);
    const auto bad_gpu = relocate_gpu({{UINT64_MAX, 0, 1, RelocationKind::absolute64}}, 8);
    assert(!bad_gpu && bad_gpu.value.patches.empty() && bad_gpu.used == Device::gpu);
#else
    const auto explicit_gpu = relocate({}, 0, Device::gpu);
    assert(!explicit_gpu && explicit_gpu.used == Device::gpu);
#endif
}

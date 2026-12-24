#include "../src/gpu_compile/relocation.hpp"
#include "../src/gpu_compile/relocation_detail.hpp"
#include "../src/native/link/gpu_relocations.h"
#include "../src/native/object/object_file.h"
#include "../src/aarch64/link.h"

#include <cassert>
#include <cstdint>
#include <string>
#include <vector>

using namespace cxc::gpu_compile;

static void expect_absolute32_patches(Device device) {
    const std::vector<RelocationInput> inputs{
        {UINT64_C(0xffffffff80000000), 20, 0, RelocationKind::signed_absolute32},
        {UINT64_C(0xffffffff), 0, 0, RelocationKind::absolute32},
        {0, 4, INT64_C(2147483647), RelocationKind::signed_absolute32},
        {0, 8, -INT64_C(2147483648), RelocationKind::signed_absolute32},
        {0, 12, -1, RelocationKind::signed_absolute32},
        {UINT64_C(0x100000001), 16, -2, RelocationKind::absolute32},
        {UINT64_C(0xffffffff00000001), 24, 0, RelocationKind::absolute64},
        {0, 32, 0, RelocationKind::absolute32},
        {UINT64_MAX, 36, 0, RelocationKind::signed_absolute32},
        {UINT64_C(2147483648), 40, -INT64_C(4294967296), RelocationKind::signed_absolute32}
    };
    const auto out = relocate(inputs, 44, device, UINT64_MAX);
    assert(out && out.value.patches.size() == inputs.size());
    assert(out.used == device);
    assert((out.value.input_indices == std::vector<std::uint32_t>{1, 2, 3, 4, 5, 0, 6, 7, 8, 9}));
    for (const auto& patch : out.value.patches) {
        assert(patch.size == (patch.offset == 24 ? 8 : 4));
    }
    std::vector<std::uint8_t> section(44, 0xaa);
    std::string error;
    assert(apply_relocation_patches(section, out.value, error));
    assert(error.empty());
    assert((section == std::vector<std::uint8_t>{
        0xff, 0xff, 0xff, 0xff,
        0xff, 0xff, 0xff, 0x7f,
        0x00, 0x00, 0x00, 0x80,
        0xff, 0xff, 0xff, 0xff,
        0xff, 0xff, 0xff, 0xff,
        0x00, 0x00, 0x00, 0x80,
        0x01, 0x00, 0x00, 0x00, 0xff, 0xff, 0xff, 0xff,
        0x00, 0x00, 0x00, 0x00,
        0xff, 0xff, 0xff, 0xff,
        0x00, 0x00, 0x00, 0x80
    }));
}

static void expect_failure(const std::vector<RelocationInput>& inputs,
                           std::size_t size, Device device,
                           std::uint64_t address = 0) {
    const auto out = relocate(inputs, size, device, address);
    assert(!out && out.used == device);
    assert(!out.error.empty());
    assert(out.value.patches.empty());
    assert(out.value.input_indices.empty());
}

static void expect_absolute32_failures(Device device) {
    // Unsigned overflow, unsigned negative and signed non-sign-extended values.
    expect_failure({{UINT64_C(0x100000000), 0, 0, RelocationKind::absolute32}}, 4, device);
    expect_failure({{0, 0, -1, RelocationKind::absolute32}}, 4, device);
    expect_failure({{UINT64_C(0xffffffff80000000), 0, 0, RelocationKind::absolute32}}, 4, device);
    expect_failure({{UINT64_C(0x80000000), 0, 0, RelocationKind::signed_absolute32}}, 4, device);
    expect_failure({{UINT64_C(0xffffffff7fffffff), 0, 0, RelocationKind::signed_absolute32}}, 4, device);
    expect_failure({{0, 0, -INT64_C(2147483649), RelocationKind::signed_absolute32}}, 4, device);
    expect_failure({{0, 0, INT64_MIN, RelocationKind::signed_absolute32}}, 4, device);
    expect_failure({{UINT64_MAX, 0, 1, RelocationKind::signed_absolute32}}, 4, device);
    expect_failure({{UINT64_MAX, 0, 1, RelocationKind::absolute32}}, 4, device);

    // Bounds and overlapping ranges include both new kinds and existing kinds.
    expect_failure({{1, 0, 0, RelocationKind::absolute32}}, 3, device);
    expect_failure({{1, 5, 0, RelocationKind::signed_absolute32}}, 8, device);
    expect_failure({{1, UINT64_MAX, 0, RelocationKind::absolute32}}, 8, device);
    expect_failure({{1, 0, 0, RelocationKind::absolute32},
                    {2, 0, 0, RelocationKind::signed_absolute32}}, 8, device);
    expect_failure({{1, 0, 0, RelocationKind::absolute32},
                    {2, 3, 0, RelocationKind::absolute64}}, 12, device);
    expect_failure({{1, 0, 0, RelocationKind::absolute64},
                    {2, 7, 0, RelocationKind::signed_absolute32}}, 12, device);
    // A later calculation failure must discard earlier successful patches.
    expect_failure({{1, 0, 0, RelocationKind::absolute32},
                    {UINT64_C(0x80000000), 4, 0, RelocationKind::signed_absolute32}}, 8, device);
}

static void expect_status_and_atomic_apply() {
    using namespace cxc::gpu_compile::relocation_detail;
    BytePatch patch;
    assert(calculate({UINT64_C(0x100000000), 0, 0, RelocationKind::absolute32},
                     4, 0, patch) == Status::absolute_range);
    assert(calculate({UINT64_C(0x80000000), 0, 0, RelocationKind::signed_absolute32},
                     4, 0, patch) == Status::absolute_range);
    assert(calculate({UINT64_MAX, 0, 1, RelocationKind::absolute32},
                     4, 0, patch) == Status::symbol_overflow);
    assert(calculate({0, 0, -1, RelocationKind::absolute64},
                     8, 0, patch) == Status::symbol_overflow);
    assert(calculate({1, 1, 0, RelocationKind::signed_absolute32},
                     4, 0, patch) == Status::bounds);

    const auto out = relocate_cpu({{1, 0, 0, RelocationKind::absolute32},
                                   {2, 4, 0, RelocationKind::signed_absolute32}}, 8);
    assert(out);
    auto malformed = out.value;
    malformed.patches[1].offset = 3;
    std::vector<std::uint8_t> section(8, 0xcc);
    std::string error;
    assert(!apply_relocation_patches(section, malformed, error));
    assert((section == std::vector<std::uint8_t>(8, 0xcc)));
    malformed = out.value;
    malformed.patches[1].offset = 5;
    assert(!apply_relocation_patches(section, malformed, error));
    assert((section == std::vector<std::uint8_t>(8, 0xcc)));
}

static void expect_native_adapters() {
    using native::link::RelocationDevice;
    using native::link::RelocationArchitecture;
    std::vector<std::uint8_t> x86(8,0);
    const std::vector<native::link::ResolvedRelocation> entries{
        {0,0xdeadbeef,0,native::object::R_X86_64_32},
        {4,0,-1,native::object::R_X86_64_32S}};
    auto result=native::link::apply_native_relocations(x86,entries,0x1000,RelocationDevice::cpu);
    assert(result);
    assert((x86==std::vector<std::uint8_t>{0xef,0xbe,0xad,0xde,0xff,0xff,0xff,0xff}));
    std::vector<std::uint8_t> arm(4,0);
    result=native::link::apply_native_relocations(arm,{{0,0x12345678,0,aarch64::Abs32}},
        0x1000,RelocationDevice::cpu,RelocationArchitecture::aarch64);
    assert(result && arm[0]==0x78 && arm[3]==0x12);
}

int main() {
    expect_native_adapters();
    expect_absolute32_patches(Device::cpu);
    expect_absolute32_failures(Device::cpu);
    expect_status_and_atomic_apply();
#ifdef CXC_GPU_CUDA
    expect_absolute32_patches(Device::gpu);
    expect_absolute32_failures(Device::gpu);
#endif
}

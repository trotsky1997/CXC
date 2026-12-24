#include "../src/gpu_compile/aarch64_address_pair_relocation.hpp"

#include <cassert>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

using namespace cxc::gpu_compile;

namespace {

std::vector<std::uint8_t> pair_bytes(std::uint32_t adrp = 0x90000005u,
                                     std::uint32_t add = 0x910000a7u)
{
    std::vector<std::uint8_t> bytes(8);
    for (unsigned i = 0; i < 4; ++i) {
        bytes[i] = static_cast<std::uint8_t>(adrp >> (8 * i));
        bytes[i + 4] = static_cast<std::uint8_t>(add >> (8 * i));
    }
    return bytes;
}

std::uint32_t word(const BytePatch& patch, unsigned offset)
{
    std::uint32_t result = 0;
    for (unsigned i = 0; i < 4; ++i)
        result |= static_cast<std::uint32_t>(patch.bytes[offset + i]) << (8 * i);
    return result;
}

void expect_pair(std::uint64_t place, std::uint64_t target,
                 std::uint32_t expected_adrp, std::uint32_t expected_add)
{
    const auto result = relocate_aarch64_address_pairs({{target, 0, 0}}, pair_bytes(), place);
    assert(result);
    assert(result.used == Device::cpu);
    assert(result.value.patches.size() == 1);
    assert(result.value.input_indices == std::vector<std::uint32_t>{0});
    const auto& patch = result.value.patches[0];
    assert(patch.offset == 0 && patch.size == 8);
    assert(word(patch, 0) == expected_adrp);
    assert(word(patch, 4) == expected_add);
}

void test_encoding()
{
    expect_pair(0x1000, 0x1abc, 0x90000005u, 0x912af0a7u);
    expect_pair(0x1ffc, 0x2001, 0xb0000005u, 0x910004a7u);
    expect_pair(0x3000, 0x1fff, 0xd0ffffe5u, 0x913ffca7u);
    expect_pair(0x2000, 0x2000, 0x90000005u, 0x910000a7u);
    // Signed 21-bit page endpoints.
    expect_pair(0x1000, 0x100000000ull, 0xf07fffe5u, 0x910000a7u);
    expect_pair(0x100000000ull, 0, 0x90800005u, 0x910000a7u);

    // Existing immediate bits are replaced, with registers and width preserved.
    const auto result = relocate_aarch64_address_pairs({{0x2345, 0, 0}},
        pair_bytes(0xf0ffffe5u, 0x113ffca7u), 0x1000);
    assert(result);
    assert(word(result.value.patches[0], 0) == 0xb0000005u);
    assert(word(result.value.patches[0], 4) == 0x110d14a7u);
}

void test_errors()
{
    const auto bytes = pair_bytes();
    auto result = relocate_aarch64_address_pairs({{0x100000000ull, 0, 0}}, bytes, 0);
    assert(!result && result.error.find("signed 21-bit") != std::string::npos);
    result = relocate_aarch64_address_pairs({{0, 0, 0}}, bytes, 0x100001000ull);
    assert(!result && result.error.find("signed 21-bit") != std::string::npos);
    result = relocate_aarch64_address_pairs({{0, 0, -1}}, bytes, 0);
    assert(!result && result.error.find("overflows") != std::string::npos);
    result = relocate_aarch64_address_pairs({{UINT64_MAX, 0, 1}}, bytes, 0);
    assert(!result);
    result = relocate_aarch64_address_pairs({{0, 0, std::numeric_limits<std::int64_t>::min()}}, bytes, 0);
    assert(!result);
    result = relocate_aarch64_address_pairs({{0, 0, 0}}, bytes, 1);
    assert(!result && result.error.find("aligned") != std::string::npos);
    result = relocate_aarch64_address_pairs({{0, 1, 0}}, bytes, 0);
    assert(!result);
    result = relocate_aarch64_address_pairs({{0, 0, 0}}, pair_bytes(0x14000000u), 0);
    assert(!result && result.error.find("ADRP") != std::string::npos);
    result = relocate_aarch64_address_pairs({{0, 0, 0}}, pair_bytes(0x90000005u, 0x914000a7u), 0);
    assert(!result && result.error.find("unshifted") != std::string::npos);
    result = relocate_aarch64_address_pairs({{0, 0, 0}}, pair_bytes(0x90000005u, 0x910000c7u), 0);
    assert(!result && result.error.find("register") != std::string::npos);
    result = relocate_aarch64_address_pairs({{0, 0, 0}}, std::vector<std::uint8_t>(7), 0);
    assert(!result && result.error.find("fit section") != std::string::npos);
}

void test_batch_and_application()
{
    auto section = pair_bytes();
    const auto second = pair_bytes();
    section.insert(section.end(), second.begin(), second.end());
    const auto original = section;
    const std::vector<AArch64AddressPairRelocationInput> inputs = {
        {0x3000, 8, -1}, {0x2000, 0, 1}
    };
    const auto result = relocate_aarch64_address_pairs(inputs, section, 0x1000);
    assert(result);
    assert(result.value.input_indices == (std::vector<std::uint32_t>{1, 0}));
    assert(result.value.patches[0].offset == 0);
    assert(result.value.patches[1].offset == 8);
    assert(word(result.value.patches[0], 0) == 0xb0000005u);
    assert(word(result.value.patches[0], 4) == 0x910004a7u);
    assert(word(result.value.patches[1], 0) == 0xb0000005u);
    assert(word(result.value.patches[1], 4) == 0x913ffca7u);
    std::string error;
    assert(apply_aarch64_address_pair_relocations(section, inputs, 0x1000, error));
    assert(error.empty() && section != original);
    auto overlapping = inputs;
    overlapping[0].place_offset = 4;
    section = original;
    assert(!apply_aarch64_address_pair_relocations(section, overlapping, 0x1000, error));
    assert(section == original && error.find("overlaps") != std::string::npos);
    const auto empty = relocate_aarch64_address_pairs({}, {}, 0);
    assert(empty && empty.value.patches.empty() && empty.value.input_indices.empty());
    const auto overflow = relocate_aarch64_address_pairs({{0, 8, 0}}, original, UINT64_MAX - 3);
    assert(!overflow && overflow.error.find("place overflows") != std::string::npos);
}

} // namespace

int main()
{
    test_encoding();
    test_errors();
    test_batch_and_application();
}

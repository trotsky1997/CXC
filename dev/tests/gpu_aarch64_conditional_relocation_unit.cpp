#include "gpu_compile/aarch64_conditional_relocation.hpp"

#include <cassert>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

namespace {
using namespace cxc::gpu_compile;
using Kind = AArch64ConditionalRelocationKind;
using Input = AArch64ConditionalRelocationInput;
using Bytes = std::vector<std::uint8_t>;

Bytes instruction(std::uint32_t word)
{
    return {static_cast<std::uint8_t>(word), static_cast<std::uint8_t>(word >> 8),
            static_cast<std::uint8_t>(word >> 16), static_cast<std::uint8_t>(word >> 24)};
}

std::uint32_t word_at(const Bytes& bytes, std::size_t offset)
{
    return static_cast<std::uint32_t>(bytes[offset]) |
           (static_cast<std::uint32_t>(bytes[offset + 1]) << 8) |
           (static_cast<std::uint32_t>(bytes[offset + 2]) << 16) |
           (static_cast<std::uint32_t>(bytes[offset + 3]) << 24);
}

void check_encoding(std::uint32_t original, Kind kind, std::int64_t delta, unsigned width)
{
    const std::uint64_t place = 0x400000;
    auto section = instruction(original);
    const auto target = static_cast<std::uint64_t>(static_cast<std::int64_t>(place) + delta);
    // Exercise a nonzero addend as well as the resolved symbol value.
    const std::vector<Input> inputs = {{target + 8, 0, -8, kind}};
    auto result = relocate_aarch64_conditionals(inputs, section, place);
    assert(result);
    assert(result.value.patches.size() == 1);
    assert(result.value.input_indices == std::vector<std::uint32_t>{0});
    std::string error;
    assert(apply_relocation_patches(section, result.value, error));
    const std::uint32_t mask = (std::uint32_t{1} << width) - 1;
    const auto expected = (original & ~(mask << 5)) |
        ((static_cast<std::uint32_t>(delta / 4) & mask) << 5);
    assert(word_at(section, 0) == expected);
}

void check_failure(const std::vector<Input>& inputs, const Bytes& original,
                   std::uint64_t address, const char* message)
{
    auto section = original;
    const auto result = relocate_aarch64_conditionals(inputs, section, address);
    assert(!result);
    assert(result.value.patches.empty());
    assert(result.value.input_indices.empty());
    assert(result.error.find(message) != std::string::npos);
    std::string error;
    assert(!apply_aarch64_conditional_relocations(section, inputs, address, error));
    assert(section == original);
    assert(error == result.error);
}

void run_tests()
{
    for (const auto op : {0x5400000du, 0x34ffffe7u, 0xb5ffffe9u}) {
        for (const auto delta : {std::int64_t{0}, std::int64_t{4}, std::int64_t{-4},
                                 -(std::int64_t{1} << 20), (std::int64_t{1} << 20) - 4})
            check_encoding(op, Kind::condbr19, delta, 19);
    }
    for (const auto op : {0x3607ffe3u, 0xb7ffffeau}) {
        for (const auto delta : {std::int64_t{0}, std::int64_t{4}, std::int64_t{-4},
                                 -(std::int64_t{1} << 15), (std::int64_t{1} << 15) - 4})
            check_encoding(op, Kind::tstbr14, delta, 14);
    }
    const auto cond = instruction(0x54000001u);
    const auto test = instruction(0x37000003u);
    for (const auto kind : {Kind::condbr19, Kind::tstbr14}) {
        const auto& bytes = kind == Kind::condbr19 ? cond : test;
        const std::uint64_t limit = std::uint64_t{1} << (kind == Kind::condbr19 ? 20 : 16);
        check_failure({{0x400000 + limit, 0, 0, kind}}, bytes, 0x400000, "range");
        check_failure({{0x400000 - limit - 4, 0, 0, kind}}, bytes, 0x400000, "range");
        check_failure({{0x400002, 0, 0, kind}}, bytes, 0x400000, "aligned");
    }
    check_failure({{0, 0, 0, Kind::tstbr14}}, cond, 0, "instruction is not");
    check_failure({{0, 0, 0, Kind::condbr19}}, test, 0, "instruction is not");
    check_failure({{0, 0, 0, static_cast<Kind>(255)}}, cond, 0, "unknown");
    check_failure({{0, 1, 0, Kind::condbr19}}, cond, 0, "aligned");
    check_failure({{0, 4, 0, Kind::condbr19}}, cond, 0, "fit");
    check_failure({{0, 0, 0, Kind::condbr19}}, cond, 1, "aligned");
    check_failure({{0, 0, -1, Kind::condbr19}}, cond, 0, "overflows");
    check_failure({{std::numeric_limits<std::uint64_t>::max(), 0, 1, Kind::condbr19}},
                  cond, 0, "overflows");
    check_failure({{0, 0, std::numeric_limits<std::int64_t>::min(), Kind::condbr19}},
                  cond, 0, "overflows");

    auto section = cond;
    section.insert(section.end(), test.begin(), test.end());
    const std::vector<Input> inputs = {{0x1010, 4, 0, Kind::tstbr14},
                                       {0x0ffc, 0, 0, Kind::condbr19}};
    auto result = relocate_aarch64_conditionals(inputs, section, 0x1000);
    assert(result);
    assert((result.value.input_indices == std::vector<std::uint32_t>{1, 0}));
    assert(result.value.patches[0].offset == 0);
    assert(result.value.patches[1].offset == 4);
    std::string error;
    assert(apply_aarch64_conditional_relocations(section, inputs, 0x1000, error));
    assert(word_at(section, 0) == 0x54ffffe1u);
    assert(word_at(section, 4) == 0x37000063u);
    check_failure({{0x1000, 0, 0, Kind::condbr19}, {0x1000, 0, 0, Kind::condbr19}},
                  cond, 0x1000, "overlaps");
    check_failure({{0, 4, 0, Kind::tstbr14}}, section,
                  std::numeric_limits<std::uint64_t>::max() - 3, "overflows");
    auto empty = relocate_aarch64_conditionals({}, {}, 0);
    assert(empty && empty.value.patches.empty() && empty.value.input_indices.empty());
}
} // namespace

int main()
{
    run_tests();
    return 0;
}

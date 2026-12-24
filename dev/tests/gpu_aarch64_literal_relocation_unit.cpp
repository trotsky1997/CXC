#include "../src/gpu_compile/aarch64_literal_relocation.hpp"
#include "../src/native/link/gpu_relocations.h"
#include "../src/aarch64/link.h"

#include <cassert>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

using namespace cxc::gpu_compile;

namespace {

using Kind = AArch64LiteralRelocationKind;
using Status = literal_detail::Status;

std::uint32_t word(const BytePatch& patch)
{
    return static_cast<std::uint32_t>(patch.bytes[0]) |
           (static_cast<std::uint32_t>(patch.bytes[1]) << 8) |
           (static_cast<std::uint32_t>(patch.bytes[2]) << 16) |
           (static_cast<std::uint32_t>(patch.bytes[3]) << 24);
}

Status calculate(Kind kind, std::uint32_t instruction, std::uint64_t symbol,
                 std::int64_t addend, std::uint64_t base, std::uint64_t offset,
                 BytePatch& patch)
{
    AArch64LiteralRelocationInput input{symbol, offset, addend, kind};
    return literal_detail::calculate({input, instruction}, base, patch);
}

void test_load()
{
    BytePatch patch{};
    constexpr std::uint32_t original = 0x58ffffe9u;
    assert(calculate(Kind::ld_prel_lo19, original, 0x100008, 0, 0x100000, 0, patch) == Status::ok);
    assert(word(patch) == 0x58000049u);
    assert(patch.size == 4 && patch.offset == 0);
    assert(calculate(Kind::ld_prel_lo19, original, 0, 0, 0x100000, 0, patch) == Status::ok);
    assert(word(patch) == 0x58800009u);
    assert(calculate(Kind::ld_prel_lo19, original, 0x1ffffc, 0, 0x100000, 0, patch) == Status::ok);
    assert(word(patch) == 0x587fffe9u);
    assert(calculate(Kind::ld_prel_lo19, original, 0x200000, 0, 0x100000, 0, patch) == Status::range);
    assert(calculate(Kind::ld_prel_lo19, original, 0, 0, 0x100004, 0, patch) == Status::range);
    assert(calculate(Kind::ld_prel_lo19, original, 0x100001, 0, 0x100000, 0, patch) == Status::displacement_alignment);
    assert(calculate(Kind::ld_prel_lo19, 0x9c000000u, 4, 0, 0, 0, patch) == Status::ok);
    assert(calculate(Kind::ld_prel_lo19, 0xd8000000u, 4, 0, 0, 0, patch) == Status::ok);
    assert(calculate(Kind::ld_prel_lo19, 0x10000000u, 0, 0, 0, 0, patch) == Status::invalid_instruction);
}

void test_adr()
{
    BytePatch patch{};
    constexpr std::uint32_t original = 0x70ffffe5u;
    assert(calculate(Kind::adr_prel_lo21, original, 0x100002, 1, 0x100000, 0, patch) == Status::ok);
    assert(word(patch) == 0x70000005u);
    assert(calculate(Kind::adr_prel_lo21, original, 0x0fffff, 0, 0x100000, 0, patch) == Status::ok);
    assert(word(patch) == 0x70ffffe5u);
    assert(calculate(Kind::adr_prel_lo21, original, 0, 0, 0x100000, 0, patch) == Status::ok);
    assert(word(patch) == 0x10800005u);
    assert(calculate(Kind::adr_prel_lo21, original, 0x1fffff, 0, 0x100000, 0, patch) == Status::ok);
    assert(word(patch) == 0x707fffe5u);
    assert(calculate(Kind::adr_prel_lo21, original, 0x200000, 0, 0x100000, 0, patch) == Status::range);
    assert(calculate(Kind::adr_prel_lo21, 0x90000000u, 0, 0, 0, 0, patch) == Status::invalid_instruction);
}

void test_arithmetic()
{
    BytePatch patch{};
    constexpr auto max = std::numeric_limits<std::uint64_t>::max();
    assert(calculate(Kind::adr_prel_lo21, 0x10000000u, max, 1, 0, 0, patch) == Status::symbol_overflow);
    assert(calculate(Kind::adr_prel_lo21, 0x10000000u, 0, -1, 0, 0, patch) == Status::symbol_overflow);
    assert(calculate(Kind::adr_prel_lo21, 0x10000000u, 0, std::numeric_limits<std::int64_t>::min(), 0, 0, patch) == Status::symbol_overflow);
    assert(calculate(Kind::adr_prel_lo21, 0x10000000u, 0, 0, max, 4, patch) == Status::place_overflow);
    assert(calculate(Kind::adr_prel_lo21, 0x10000000u, 0, 0, 1, 0, patch) == Status::place_alignment);
    assert(calculate(Kind::adr_prel_lo21, 0x10000000u, 0, 0, 0, 1, patch) == Status::place_alignment);
    assert(calculate(static_cast<Kind>(255), 0, 0, 0, 0, 0, patch) == Status::invalid_kind);
    assert(calculate(Kind::adr_prel_lo21, 0x10000000u, max - 3, 0, max - 3, 0, patch) == Status::ok);
}

void test_transaction()
{
    const std::vector<std::uint8_t> original{0, 0, 0, 0x58, 1, 0, 0, 0x10};
    auto section = original;
    std::vector<AArch64LiteralRelocationInput> inputs{
        {0x1005, 4, 0, Kind::adr_prel_lo21},
        {0x1008, 0, 0, Kind::ld_prel_lo19}
    };
    std::string error;
    assert(apply_aarch64_literal_relocations(section, inputs, 0x1000, error));
    assert((section == std::vector<std::uint8_t>{0x40, 0, 0, 0x58, 1, 0, 0, 0x30}));
    const auto result = relocate_aarch64_literals(inputs, original, 0x1000);
    assert(result);
    assert((result.value.input_indices == std::vector<std::uint32_t>{1, 0}));
    section = original;
    inputs[0].place_offset = 2;
    assert(!apply_aarch64_literal_relocations(section, inputs, 0x1000, error));
    assert(section == original && !error.empty());
    inputs[0].place_offset = 4;
    inputs[0].symbol_value = 0x200004;
    assert(!apply_aarch64_literal_relocations(section, inputs, 0x1000, error));
    assert(section == original);
    inputs[0].place_offset = 8;
    assert(!apply_aarch64_literal_relocations(section, inputs, 0x1000, error));
    assert(section == original);
    inputs[0].place_offset = 0;
    assert(!apply_aarch64_literal_relocations(section, inputs, 0x1000, error));
    assert(section == original);
    assert(apply_aarch64_literal_relocations(section, {}, 0, error));
    assert(section == original);
}

} // namespace

int main()
{
    test_load();
    test_adr();
    test_arithmetic();
    test_transaction();
    std::vector<std::uint8_t> section{0,0,0,0x58,1,0,0,0x10};
    const std::vector<native::link::ResolvedRelocation> entries{
        {0,0x1008,0,aarch64::LdPrelLo19}, {4,0x1005,0,aarch64::AdrPrelLo21}};
    auto linked=native::link::apply_native_relocations(section,entries,0x1000,
        native::link::RelocationDevice::cpu,native::link::RelocationArchitecture::aarch64);
    assert(linked);
    assert((section==std::vector<std::uint8_t>{0x40,0,0,0x58,1,0,0,0x30}));
    return 0;
}

#include "../src/gpu_compile/aarch64_branch_relocation_cuda.hpp"

#include <cassert>
#include <cstdint>
#include <string>
#include <vector>

using namespace cxc::gpu_compile;

namespace {
void put_word(std::vector<std::uint8_t>& bytes, std::size_t offset, std::uint32_t word)
{
    bytes[offset] = static_cast<std::uint8_t>(word);
    bytes[offset + 1] = static_cast<std::uint8_t>(word >> 8);
    bytes[offset + 2] = static_cast<std::uint8_t>(word >> 16);
    bytes[offset + 3] = static_cast<std::uint8_t>(word >> 24);
}

std::uint32_t get_word(const std::uint8_t* bytes)
{
    return static_cast<std::uint32_t>(bytes[0]) |
           (static_cast<std::uint32_t>(bytes[1]) << 8) |
           (static_cast<std::uint32_t>(bytes[2]) << 16) |
           (static_cast<std::uint32_t>(bytes[3]) << 24);
}

AArch64BranchRelocationInput row(std::uint64_t symbol, std::uint64_t offset,
                                 AArch64BranchRelocationKind kind)
{
    AArch64BranchRelocationInput input{};
    input.symbol_value = symbol;
    input.place_offset = offset;
    input.kind = kind;
    return input;
}

void boundaries_and_fixed_instructions()
{
    constexpr std::uint64_t base = std::uint64_t{1} << 27;
    std::vector<std::uint8_t> section(12);
    put_word(section, 0, 0x94000000u); // BL
    put_word(section, 4, 0x14000000u); // B
    put_word(section, 8, 0x94000000u); // BL

    const auto call = AArch64BranchRelocationKind::call26;
    const auto jump = AArch64BranchRelocationKind::jump26;
    std::vector<AArch64BranchRelocationInput> rows = {
        row(base + 8, 8, call),       // Zero displacement.
        row(4, 4, jump),              // Negative edge: -2^27 bytes.
        row(base * 2 - 4, 0, call),  // Positive edge: 2^27 - 4 bytes.
    };
    const auto result = relocate_aarch64_branches_gpu(rows, section, base);
    assert(result && result.used == Device::gpu);
    assert(result.value.patches.size() == 3);
    assert((result.value.input_indices == std::vector<std::uint32_t>{2, 1, 0}));
    assert(get_word(&result.value.patches[0].bytes[0]) == 0x95ffffffu);
    assert(get_word(&result.value.patches[1].bytes[0]) == 0x16000000u);
    assert(get_word(&result.value.patches[2].bytes[0]) == 0x94000000u);

    rows[2].symbol_value = base * 2;
    const auto outside = relocate_aarch64_branches_gpu(rows, section, base);
    assert(!outside && outside.error.find("signed 28-bit byte range") != std::string::npos);
    rows[2].symbol_value = base * 2 - 4;
    rows[1].symbol_value = 0;
    assert(!relocate_aarch64_branches_gpu(rows, section, base));
    rows[1].symbol_value = 4;
    rows[0].place_offset = 1;
    const auto misaligned = relocate_aarch64_branches_gpu(rows, section, base);
    assert(!misaligned && misaligned.error.find("not 4-byte aligned") != std::string::npos);
}

void atomic_failure_and_opcode_check()
{
    std::vector<std::uint8_t> section(8);
    put_word(section, 0, 0x94000000u);
    put_word(section, 4, 0x14000000u);
    const auto original = section;
    std::vector<AArch64BranchRelocationInput> rows = {
        row(4, 0, AArch64BranchRelocationKind::call26),
        row(0x08000004u, 4, AArch64BranchRelocationKind::jump26)
    };
    std::string error;
    assert(!apply_aarch64_branch_relocations_gpu(section, rows, 0, error));
    assert(section == original);
    rows[0].symbol_value = 8;
    rows[1].kind = AArch64BranchRelocationKind::call26;
    auto wrong_opcode = relocate_aarch64_branches_gpu(rows, section, 0);
    assert(!wrong_opcode);
    assert(wrong_opcode.error.find("not BL") != std::string::npos);
}
} // namespace

int main()
{
    boundaries_and_fixed_instructions();
    atomic_failure_and_opcode_check();
    return 0;
}

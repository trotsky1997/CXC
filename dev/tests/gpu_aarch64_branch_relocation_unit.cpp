#include "../src/gpu_compile/aarch64_branch_relocation.hpp"

#include <cassert>
#include <cstdint>
#include <string>
#include <vector>

namespace {
using namespace cxc::gpu_compile;

std::uint32_t word_at(const std::vector<std::uint8_t>& bytes, std::size_t offset)
{
    return static_cast<std::uint32_t>(bytes[offset]) |
           (static_cast<std::uint32_t>(bytes[offset + 1]) << 8) |
           (static_cast<std::uint32_t>(bytes[offset + 2]) << 16) |
           (static_cast<std::uint32_t>(bytes[offset + 3]) << 24);
}

void call26_encodes_forward_and_preserves_opcode()
{
    std::vector<std::uint8_t> section{0x00, 0x00, 0x00, 0x94}; // BL #0
    AArch64BranchRelocationInput input;
    input.symbol_value = 0x1010;
    input.place_offset = 0;
    input.kind = AArch64BranchRelocationKind::call26;
    std::string error;
    assert(apply_aarch64_branch_relocations(section, {input}, 0x1000, error));
    assert(error.empty());
    assert(word_at(section, 0) == 0x94000004u);
}

void jump26_encodes_negative_displacement()
{
    std::vector<std::uint8_t> section{0x00, 0x00, 0x00, 0x14}; // B #0
    AArch64BranchRelocationInput input;
    input.symbol_value = 0x0ff0;
    input.place_offset = 0;
    input.kind = AArch64BranchRelocationKind::jump26;
    std::string error;
    assert(apply_aarch64_branch_relocations(section, {input}, 0x1000, error));
    assert(word_at(section, 0) == 0x17fffffcu);
}

void rejects_unaligned_displacement_without_mutation()
{
    std::vector<std::uint8_t> section{0x00, 0x00, 0x00, 0x94};
    const auto original = section;
    AArch64BranchRelocationInput input;
    input.symbol_value = 0x1002;
    input.kind = AArch64BranchRelocationKind::call26;
    std::string error;
    assert(!apply_aarch64_branch_relocations(section, {input}, 0x1000, error));
    assert(error == "AArch64 branch relocation 0: branch displacement is not 4-byte aligned");
    assert(section == original);
}

void rejects_out_of_range_without_mutation()
{
    std::vector<std::uint8_t> section{0x00, 0x00, 0x00, 0x14};
    const auto original = section;
    AArch64BranchRelocationInput input;
    input.symbol_value = (std::uint64_t{1} << 27) + 0x1000;
    input.kind = AArch64BranchRelocationKind::jump26;
    std::string error;
    assert(!apply_aarch64_branch_relocations(section, {input}, 0x1000, error));
    assert(error == "AArch64 branch relocation 0: branch target is outside signed 28-bit byte range");
    assert(section == original);
}

void rejects_wrong_opcode_and_bad_place()
{
    std::vector<std::uint8_t> section{0x00, 0x00, 0x00, 0x14};
    AArch64BranchRelocationInput input;
    input.symbol_value = 0;
    input.kind = AArch64BranchRelocationKind::call26;
    std::string error;
    assert(!apply_aarch64_branch_relocations(section, {input}, 0, error));
    assert(error == "AArch64 branch relocation 0: instruction is not BL (CALL26)");

    input.place_offset = 1;
    assert(!apply_aarch64_branch_relocations(section, {input}, 0, error));
    assert(error == "AArch64 branch relocation 0: instruction place is not 4-byte aligned");
}

void sorts_inputs_and_reports_original_indices()
{
    std::vector<std::uint8_t> section{
        0x00, 0x00, 0x00, 0x14,
        0x00, 0x00, 0x00, 0x94
    };
    AArch64BranchRelocationInput later;
    later.symbol_value = 0x1008;
    later.place_offset = 4;
    later.kind = AArch64BranchRelocationKind::call26;
    AArch64BranchRelocationInput earlier;
    earlier.symbol_value = 0x1000;
    earlier.place_offset = 0;
    earlier.kind = AArch64BranchRelocationKind::jump26;
    const auto outcome = relocate_aarch64_branches({later, earlier}, section, 0x1000);
    assert(outcome);
    assert(outcome.value.input_indices.size() == 2);
    assert(outcome.value.input_indices[0] == 1);
    assert(outcome.value.input_indices[1] == 0);
    assert(outcome.value.patches[0].offset == 0);
    assert(outcome.value.patches[1].offset == 4);
}

} // namespace

int main()
{
    call26_encodes_forward_and_preserves_opcode();
    jump26_encodes_negative_displacement();
    rejects_unaligned_displacement_without_mutation();
    rejects_out_of_range_without_mutation();
    rejects_wrong_opcode_and_bad_place();
    sorts_inputs_and_reports_original_indices();
    return 0;
}

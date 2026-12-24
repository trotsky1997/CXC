#include "aarch64_address_pair_relocation.hpp"

#include <algorithm>
#include <numeric>

namespace cxc { namespace gpu_compile {
namespace {

std::string indexed_error(std::uint32_t index, const char* message)
{
    return "AArch64 address pair relocation " + std::to_string(index) + ": " + message;
}

std::uint32_t read_word(const std::vector<std::uint8_t>& section, std::size_t offset)
{
    return static_cast<std::uint32_t>(section[offset]) |
        (static_cast<std::uint32_t>(section[offset + 1]) << 8) |
        (static_cast<std::uint32_t>(section[offset + 2]) << 16) |
        (static_cast<std::uint32_t>(section[offset + 3]) << 24);
}

const char* error_message(AArch64AddressPairError error)
{
    using Error = AArch64AddressPairError;
    switch (error) {
    case Error::symbol_overflow: return "symbol plus addend overflows uint64";
    case Error::place_overflow: return "section address plus place overflows uint64";
    case Error::alignment: return "instruction place is not 4-byte aligned";
    case Error::range: return "ADRP target is outside signed 21-bit page range";
    case Error::invalid_adrp: return "first instruction is not ADRP";
    case Error::invalid_add: return "second instruction is not unshifted ADD immediate";
    case Error::register_mismatch: return "ADRP destination does not match ADD base register";
    default: return "unknown address pair relocation failure";
    }
}

} // namespace
namespace address_pair_detail {

bool prepare(const std::vector<AArch64AddressPairRelocationInput>& inputs,
             const std::vector<std::uint8_t>& section,
             std::vector<std::uint32_t>& order,
             std::vector<InstructionPair>& instructions, std::string& error)
{
    error.clear();
    order.clear();
    instructions.clear();
    if (inputs.size() > UINT32_MAX) {
        error = "AArch64 address pair relocation count exceeds 32-bit input index capacity";
        return false;
    }
    order.resize(inputs.size());
    std::iota(order.begin(), order.end(), 0u);
    std::stable_sort(order.begin(), order.end(), [&](std::uint32_t a, std::uint32_t b) {
        return inputs[a].place_offset < inputs[b].place_offset;
    });
    std::uint64_t previous_offset = 0;
    bool have_previous = false;
    instructions.reserve(inputs.size());
    for (const auto index : order) {
        const auto offset = inputs[index].place_offset;
        if ((offset & 3u) != 0) {
            error = indexed_error(index, "instruction place is not 4-byte aligned");
            return false;
        }
        if (offset > section.size() || 8 > section.size() - offset) {
            error = indexed_error(index, "8-byte instruction pair does not fit section");
            return false;
        }
        if (have_previous && offset - previous_offset < 8) {
            error = indexed_error(index, "patch overlaps another relocation");
            return false;
        }
        const auto pos = static_cast<std::size_t>(offset);
        instructions.push_back(InstructionPair{read_word(section, pos), read_word(section, pos + 4)});
        previous_offset = offset;
        have_previous = true;
    }
    return true;
}

Outcome<RelocationResult> collect(Device device,
    const std::vector<std::uint32_t>& order,
    const std::vector<BytePatch>& patches,
    const std::vector<AArch64AddressPairError>& errors)
{
    Outcome<RelocationResult> out;
    out.used = device;
    for (std::size_t i = 0; i < errors.size(); ++i) {
        if (errors[i] != AArch64AddressPairError::ok) {
            out.error = indexed_error(order[i], error_message(errors[i]));
            return out;
        }
    }
    out.value.patches = patches;
    out.value.input_indices = order;
    return out;
}

} // namespace address_pair_detail

Outcome<RelocationResult> relocate_aarch64_address_pairs(
    const std::vector<AArch64AddressPairRelocationInput>& inputs,
    const std::vector<std::uint8_t>& section, std::uint64_t section_address)
{
    Outcome<RelocationResult> out;
    out.used = Device::cpu;
    std::vector<std::uint32_t> order;
    std::vector<address_pair_detail::InstructionPair> instructions;
    if (!address_pair_detail::prepare(inputs, section, order, instructions, out.error)) return out;
    std::vector<BytePatch> patches(order.size());
    std::vector<AArch64AddressPairError> errors(order.size());
    for (std::size_t i = 0; i < order.size(); ++i) {
        errors[i] = address_pair_detail::calculate(inputs[order[i]], instructions[i], section_address, patches[i]);
    }
    return address_pair_detail::collect(Device::cpu, order, patches, errors);
}

bool apply_aarch64_address_pair_relocations(
    std::vector<std::uint8_t>& section,
    const std::vector<AArch64AddressPairRelocationInput>& inputs,
    std::uint64_t section_address, std::string& error)
{
    error.clear();
    auto outcome = relocate_aarch64_address_pairs(inputs, section, section_address);
    if (!outcome) {
        error = outcome.error;
        return false;
    }
    auto updated = section;
    if (!apply_relocation_patches(updated, outcome.value, error)) return false;
    section.swap(updated);
    return true;
}

} } // namespace cxc::gpu_compile

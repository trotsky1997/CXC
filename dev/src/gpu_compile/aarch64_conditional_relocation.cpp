#include "aarch64_conditional_relocation.hpp"

#include <algorithm>
#include <limits>
#include <numeric>

namespace cxc { namespace gpu_compile {
namespace conditional_detail {
namespace {

std::uint32_t read_word(const std::vector<std::uint8_t>& section, std::size_t offset)
{
    return static_cast<std::uint32_t>(section[offset]) |
           (static_cast<std::uint32_t>(section[offset + 1]) << 8) |
           (static_cast<std::uint32_t>(section[offset + 2]) << 16) |
           (static_cast<std::uint32_t>(section[offset + 3]) << 24);
}

bool matches(std::uint32_t word, AArch64ConditionalRelocationKind kind)
{
    if (kind == AArch64ConditionalRelocationKind::tstbr14)
        return (word & 0x7e000000u) == 0x36000000u; // TBZ or TBNZ
    // B.cond and CBZ/CBNZ, including both register widths.
    return (word & 0xff000010u) == 0x54000000u ||
           (word & 0x7e000000u) == 0x34000000u;
}

} // namespace

std::string indexed_error(std::uint32_t index, const char* message)
{
    return "AArch64 conditional relocation " + std::to_string(index) + ": " + message;
}

const char* status_message(Status status)
{
    switch (status) {
    case Status::ok: return "success";
    case Status::symbol_overflow: return "symbol plus addend overflows uint64";
    case Status::place_overflow: return "section address plus place overflows uint64";
    case Status::place_alignment: return "instruction address is not 4-byte aligned";
    case Status::target_alignment: return "branch target is not 4-byte aligned";
    case Status::range: return "branch target is outside signed immediate range";
    }
    return "unknown relocation failure";
}

bool prepare(const std::vector<AArch64ConditionalRelocationInput>& inputs,
             const std::vector<std::uint8_t>& section,
             std::vector<Prepared>& prepared,
             std::vector<std::uint32_t>& indices, std::string& error)
{
    prepared.clear();
    indices.clear();
    error.clear();
    if (inputs.size() > std::numeric_limits<std::uint32_t>::max()) {
        error = "AArch64 conditional relocation count exceeds 32-bit input index capacity";
        return false;
    }
    std::vector<std::uint32_t> order(inputs.size());
    std::iota(order.begin(), order.end(), 0u);
    std::stable_sort(order.begin(), order.end(), [&](std::uint32_t a, std::uint32_t b) {
        return inputs[a].place_offset < inputs[b].place_offset;
    });
    std::uint64_t previous_end = 0;
    for (const auto index : order) {
        const auto& in = inputs[index];
        const char* error_message = nullptr;
        if (in.kind != AArch64ConditionalRelocationKind::condbr19 &&
            in.kind != AArch64ConditionalRelocationKind::tstbr14)
            error_message = "unknown relocation kind";
        else if (in.place_offset & 3u)
            error_message = "instruction place is not 4-byte aligned";
        else if (in.place_offset > section.size() || section.size() - in.place_offset < 4)
            error_message = "4-byte instruction does not fit section";
        else if (!prepared.empty() && in.place_offset < previous_end)
            error_message = "patch overlaps another relocation";
        if (error_message) {
            error = indexed_error(index, error_message);
            prepared.clear();
            indices.clear();
            return false;
        }
        const auto word = read_word(section, static_cast<std::size_t>(in.place_offset));
        if (!matches(word, in.kind)) {
            error = indexed_error(index, in.kind == AArch64ConditionalRelocationKind::condbr19
                ? "instruction is not B.cond or CBZ/CBNZ (CONDBR19)"
                : "instruction is not TBZ/TBNZ (TSTBR14)");
            prepared.clear();
            indices.clear();
            return false;
        }
        prepared.push_back(Prepared{in, word});
        indices.push_back(index);
        previous_end = in.place_offset + 4;
    }
    return true;
}

} // namespace conditional_detail

Outcome<RelocationResult> relocate_aarch64_conditionals(
    const std::vector<AArch64ConditionalRelocationInput>& inputs,
    const std::vector<std::uint8_t>& section,
    std::uint64_t section_address)
{
    Outcome<RelocationResult> out;
    out.used = Device::cpu;
    std::vector<conditional_detail::Prepared> prepared;
    std::vector<std::uint32_t> indices;
    if (!conditional_detail::prepare(inputs, section, prepared, indices, out.error)) return out;
    std::vector<BytePatch> patches(prepared.size());
    for (std::size_t i = 0; i < prepared.size(); ++i) {
        const auto status = conditional_detail::calculate(prepared[i], section_address, patches[i]);
        if (status != conditional_detail::Status::ok) {
            out.error = conditional_detail::indexed_error(indices[i], conditional_detail::status_message(status));
            return out;
        }
    }
    out.value.patches.swap(patches);
    out.value.input_indices.swap(indices);
    return out;
}

bool apply_aarch64_conditional_relocations(
    std::vector<std::uint8_t>& section,
    const std::vector<AArch64ConditionalRelocationInput>& inputs,
    std::uint64_t section_address,
    std::string& error)
{
    error.clear();
    auto outcome = relocate_aarch64_conditionals(inputs, section, section_address);
    if (!outcome) {
        error = outcome.error;
        return false;
    }
    return apply_relocation_patches(section, outcome.value, error);
}

} } // namespace cxc::gpu_compile

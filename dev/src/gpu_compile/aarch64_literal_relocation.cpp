#include "aarch64_literal_relocation.hpp"

#include <algorithm>
#include <limits>
#include <numeric>
#include <utility>

namespace cxc { namespace gpu_compile {
namespace literal_detail {

Outcome<RelocationResult> failure(const std::string& error)
{
    Outcome<RelocationResult> result{};
    result.error = error;
    return result;
}

const char* status_message(Status status)
{
    switch (status) {
    case Status::ok: return "success";
    case Status::invalid_kind: return "invalid literal relocation kind";
    case Status::symbol_overflow: return "symbol plus addend overflows";
    case Status::place_overflow: return "section address plus offset overflows";
    case Status::place_alignment: return "instruction place is not 4-byte aligned";
    case Status::displacement_alignment: return "literal displacement is not a multiple of 4";
    case Status::range: return "literal displacement is out of signed 21-bit range";
    case Status::invalid_instruction: return "instruction does not match relocation kind";
    }
    return "unknown literal relocation error";
}

bool prepare(const std::vector<AArch64LiteralRelocationInput>& inputs,
             const std::vector<std::uint8_t>& section,
             std::vector<std::uint32_t>& order,
             std::vector<Prepared>& prepared, std::string& error)
{
    order.clear();
    prepared.clear();
    error.clear();
    if (inputs.size() > std::numeric_limits<std::uint32_t>::max()) {
        error = "too many literal relocations";
        return false;
    }
    order.resize(inputs.size());
    std::iota(order.begin(), order.end(), std::uint32_t{0});
    std::stable_sort(order.begin(), order.end(), [&](std::uint32_t a, std::uint32_t b) {
        return inputs[a].place_offset < inputs[b].place_offset;
    });
    prepared.reserve(inputs.size());
    std::uint64_t previous = 0;
    for (std::size_t i = 0; i < order.size(); ++i) {
        const auto index = order[i];
        const auto& input = inputs[index];
        const auto offset = input.place_offset;
        if (offset > section.size() || section.size() - static_cast<std::size_t>(offset) < 4) {
            error = "literal relocation " + std::to_string(index) + ": instruction outside section";
            return false;
        }
        if (i && offset - previous < 4) {
            error = "literal relocation " + std::to_string(index) + ": overlapping instructions";
            return false;
        }
        previous = offset;
        const auto pos = static_cast<std::size_t>(offset);
        std::uint32_t instruction = 0;
        for (unsigned byte = 0; byte < 4; ++byte)
            instruction |= static_cast<std::uint32_t>(section[pos + byte]) << (8 * byte);
        prepared.push_back(Prepared{input, instruction});
    }
    return true;
}

Outcome<RelocationResult> collect(const std::vector<std::uint32_t>& order,
                                 const std::vector<BytePatch>& patches,
                                 const std::vector<Status>& statuses)
{
    for (std::size_t i = 0; i < statuses.size(); ++i) {
        if (statuses[i] != Status::ok)
            return failure("literal relocation " + std::to_string(order[i]) + ": " + status_message(statuses[i]));
    }
    Outcome<RelocationResult> result{};
    result.value.patches = patches;
    result.value.input_indices = order;
    return result;
}

} // namespace literal_detail

Outcome<RelocationResult> relocate_aarch64_literals(
    const std::vector<AArch64LiteralRelocationInput>& inputs,
    const std::vector<std::uint8_t>& section, std::uint64_t section_address)
{
    std::vector<std::uint32_t> order;
    std::vector<literal_detail::Prepared> prepared;
    std::string error;
    if (!literal_detail::prepare(inputs, section, order, prepared, error))
        return literal_detail::failure(error);
    std::vector<BytePatch> patches(prepared.size());
    std::vector<literal_detail::Status> statuses(prepared.size());
    for (std::size_t i = 0; i < prepared.size(); ++i)
        statuses[i] = literal_detail::calculate(prepared[i], section_address, patches[i]);
    return literal_detail::collect(order, patches, statuses);
}

bool apply_aarch64_literal_relocations(
    std::vector<std::uint8_t>& section,
    const std::vector<AArch64LiteralRelocationInput>& inputs,
    std::uint64_t section_address, std::string& error)
{
    const auto result = relocate_aarch64_literals(inputs, section, section_address);
    if (!result) {
        error = result.error;
        return false;
    }
    return apply_relocation_patches(section, result.value, error);
}

} } // namespace cxc::gpu_compile

#ifndef CXC_GPU_CUDA
namespace cxc { namespace gpu_compile {
Outcome<RelocationResult> relocate_aarch64_literals_gpu(
    const std::vector<AArch64LiteralRelocationInput>& inputs,
    const std::vector<std::uint8_t>&, std::uint64_t) {
    Outcome<RelocationResult> out;
    out.used=Device::gpu;
    if(!inputs.empty())out.error="CUDA AArch64 literal relocation unavailable";
    return out;
}
} }
#endif

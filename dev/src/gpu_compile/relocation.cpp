#include "relocation_detail.hpp"

#include <algorithm>
#include <limits>
#include <numeric>

namespace cxc { namespace gpu_compile {
namespace relocation_detail {

bool prepare(const std::vector<RelocationInput>& inputs, std::size_t section_size,
             std::vector<RelocationInput>& ordered, std::vector<std::uint32_t>& indices,
             std::string& error) {
    error.clear();
    if (inputs.size() > UINT32_MAX) { error = "relocation count exceeds 32-bit input index capacity"; return false; }
    indices.resize(inputs.size());
    std::iota(indices.begin(), indices.end(), 0u);
    std::stable_sort(indices.begin(), indices.end(), [&](std::uint32_t a, std::uint32_t b) {
        return inputs[a].place_offset < inputs[b].place_offset;
    });
    ordered.reserve(inputs.size());
    std::uint64_t end = 0;
    for (const auto index : indices) {
        const auto& in = inputs[index];
        const std::uint64_t size = in.kind == RelocationKind::absolute64 || in.kind == RelocationKind::pc_relative64 ? 8 :
                                  in.kind == RelocationKind::signed_pc_relative32 ||
                                  in.kind == RelocationKind::absolute32 ||
                                  in.kind == RelocationKind::signed_absolute32 ? 4 : 0;
        if (!size) { error = status_message(Status::kind, index); return false; }
        if (in.place_offset > section_size || size > section_size - in.place_offset) {
            error = status_message(Status::bounds, index); return false;
        }
        if (!ordered.empty() && in.place_offset < end) {
            error = "relocation " + std::to_string(index) + ": patch overlaps another relocation";
            return false;
        }
        end = in.place_offset + size;
        ordered.push_back(in);
    }
    return true;
}

std::string status_message(Status status, std::uint32_t input_index) {
    const char* text = "unknown relocation error";
    switch (status) {
    case Status::ok: return {};
    case Status::symbol_overflow: text = "symbol plus addend overflows uint64"; break;
    case Status::place_overflow: text = "section address plus place overflows uint64"; break;
    case Status::pc_range: text = "PC-relative value is outside signed 32-bit range"; break;
    case Status::kind: text = "unknown relocation kind"; break;
    case Status::bounds: text = "patch does not fit section"; break;
    case Status::absolute_range: text = "absolute value is outside 32-bit relocation range"; break;
    }
    return "relocation " + std::to_string(input_index) + ": " + text;
}
} // namespace relocation_detail

Outcome<RelocationResult> relocate_cpu(const std::vector<RelocationInput>& inputs,
                                      std::size_t section_size, std::uint64_t section_address) {
    Outcome<RelocationResult> out;
    out.used = Device::cpu;
    std::vector<RelocationInput> ordered;
    if (!relocation_detail::prepare(inputs, section_size, ordered, out.value.input_indices, out.error)) {
        out.value = {}; return out;
    }
    out.value.patches.resize(ordered.size());
    for (std::size_t i = 0; i < ordered.size(); ++i) {
        const auto status = relocation_detail::calculate(ordered[i], section_size, section_address,
                                                          out.value.patches[i]);
        if (status != relocation_detail::Status::ok) {
            out.error = relocation_detail::status_message(status, out.value.input_indices[i]);
            out.value = {}; return out;
        }
    }
    return out;
}

#ifndef CXC_GPU_CUDA
Outcome<RelocationResult> relocate_gpu(const std::vector<RelocationInput>&, std::size_t, std::uint64_t) {
    Outcome<RelocationResult> out; out.used = Device::gpu;
    out.error = "GPU backend unavailable"; return out;
}
#endif

Outcome<RelocationResult> relocate(const std::vector<RelocationInput>& inputs, std::size_t size,
                                  Device requested, std::uint64_t address) {
    if (requested == Device::cpu) return relocate_cpu(inputs, size, address);
    auto accelerated = relocate_gpu(inputs, size, address);
    if (requested == Device::gpu || accelerated) return accelerated;
    return relocate_cpu(inputs, size, address);
}

bool apply_relocation_patches(std::vector<std::uint8_t>& section,
                              const RelocationResult& result, std::string& error) {
    error.clear();
    std::uint64_t end = 0;
    for (const auto& patch : result.patches) {
        if ((patch.size != 4 && patch.size != 8) || patch.offset > section.size() ||
            patch.size > section.size() - patch.offset || patch.offset < end) {
            error = "invalid, unordered, or overlapping relocation patch"; return false;
        }
        end = patch.offset + patch.size;
    }
    for (const auto& patch : result.patches)
        std::copy(patch.bytes, patch.bytes + patch.size, section.begin() + static_cast<std::size_t>(patch.offset));
    return true;
}
} } // namespace cxc::gpu_compile

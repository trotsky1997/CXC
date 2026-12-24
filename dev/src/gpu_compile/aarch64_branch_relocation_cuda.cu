#include "aarch64_branch_relocation_cuda.hpp"

#include <cuda_runtime.h>

#include <algorithm>
#include <limits>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {
constexpr std::uint32_t kImmediateMask = 0x03ffffffu;
constexpr std::uint32_t kOpcodeMask = 0xfc000000u;
constexpr std::uint32_t kCallOpcode = 0x94000000u;
constexpr std::uint32_t kJumpOpcode = 0x14000000u;
constexpr std::int64_t kMaxDisplacement = (std::int64_t{1} << 27) - 4;

enum class Status : std::uint8_t {
    ok, symbol_overflow, place_overflow, range, alignment
};

std::string indexed_error(std::uint32_t index, const char* message)
{
    return "AArch64 branch relocation " + std::to_string(index) + ": " + message;
}

std::uint32_t read_word(const std::vector<std::uint8_t>& section, std::size_t offset)
{
    return static_cast<std::uint32_t>(section[offset]) |
           (static_cast<std::uint32_t>(section[offset + 1]) << 8) |
           (static_cast<std::uint32_t>(section[offset + 2]) << 16) |
           (static_cast<std::uint32_t>(section[offset + 3]) << 24);
}

const char* status_message(Status status)
{
    switch (status) {
    case Status::symbol_overflow: return "symbol plus addend overflows uint64";
    case Status::place_overflow: return "section address plus place overflows uint64";
    case Status::range: return "branch target is outside signed 28-bit byte range";
    case Status::alignment: return "branch displacement is not 4-byte aligned";
    default: return "unknown CUDA relocation failure";
    }
}

__device__ Status calculate(const AArch64BranchRelocationInput& in,
                            std::uint32_t original, std::uint64_t section_address,
                            BytePatch& patch)
{
    patch = BytePatch{};
    std::uint64_t target;
    if (in.addend >= 0) {
        const auto amount = static_cast<std::uint64_t>(in.addend);
        if (amount > UINT64_MAX - in.symbol_value) return Status::symbol_overflow;
        target = in.symbol_value + amount;
    } else {
        const auto amount = static_cast<std::uint64_t>(-(in.addend + 1)) + 1;
        if (amount > in.symbol_value) return Status::symbol_overflow;
        target = in.symbol_value - amount;
    }
    if (in.place_offset > UINT64_MAX - section_address) return Status::place_overflow;
    const std::uint64_t place = section_address + in.place_offset;
    std::int64_t delta;
    if (target >= place) {
        const std::uint64_t distance = target - place;
        if (distance > static_cast<std::uint64_t>(kMaxDisplacement)) return Status::range;
        delta = static_cast<std::int64_t>(distance);
    } else {
        const std::uint64_t distance = place - target;
        if (distance > (UINT64_C(1) << 27)) return Status::range;
        delta = -static_cast<std::int64_t>(distance);
    }
    if ((delta & 3) != 0) return Status::alignment;
    const std::uint32_t encoded = static_cast<std::uint32_t>(delta >> 2) & kImmediateMask;
    const std::uint32_t patched = (original & ~kImmediateMask) | encoded;
    patch.offset = in.place_offset;
    patch.size = 4;
    patch.bytes[0] = static_cast<std::uint8_t>(patched);
    patch.bytes[1] = static_cast<std::uint8_t>(patched >> 8);
    patch.bytes[2] = static_cast<std::uint8_t>(patched >> 16);
    patch.bytes[3] = static_cast<std::uint8_t>(patched >> 24);
    return Status::ok;
}

__global__ void branch_kernel(const AArch64BranchRelocationInput* inputs,
                              const std::uint32_t* originals, BytePatch* patches,
                              Status* statuses, std::size_t count,
                              std::uint64_t section_address)
{
    const std::size_t stride = static_cast<std::size_t>(blockDim.x) * gridDim.x;
    for (std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
         i < count; i += stride) {
        statuses[i] = calculate(inputs[i], originals[i], section_address, patches[i]);
    }
}

struct Allocation {
    void* pointer = nullptr;
    ~Allocation() { if (pointer) cudaFree(pointer); }
    Allocation() = default;
    Allocation(const Allocation&) = delete;
    Allocation& operator=(const Allocation&) = delete;
};

bool cuda_ok(cudaError_t status, const char* operation, std::string& error)
{
    if (status == cudaSuccess) return true;
    error = std::string(operation) + ": " + cudaGetErrorString(status);
    return false;
}
} // namespace

Outcome<RelocationResult> relocate_aarch64_branches_gpu(
    const std::vector<AArch64BranchRelocationInput>& inputs,
    const std::vector<std::uint8_t>& section, std::uint64_t section_address)
{
    Outcome<RelocationResult> out;
    out.used = Device::gpu;
    if (inputs.size() > UINT32_MAX) {
        out.error = "AArch64 branch relocation count exceeds 32-bit input index capacity";
        return out;
    }

    std::vector<std::uint32_t> order(inputs.size());
    for (std::size_t i = 0; i < order.size(); ++i) order[i] = static_cast<std::uint32_t>(i);
    std::stable_sort(order.begin(), order.end(), [&](std::uint32_t a, std::uint32_t b) {
        return inputs[a].place_offset < inputs[b].place_offset;
    });

    std::vector<AArch64BranchRelocationInput> ordered;
    std::vector<std::uint32_t> originals;
    ordered.reserve(inputs.size());
    originals.reserve(inputs.size());
    std::uint64_t previous_end = 0;
    bool have_previous = false;
    for (const auto index : order) {
        const auto& in = inputs[index];
        if (in.kind != AArch64BranchRelocationKind::call26 &&
            in.kind != AArch64BranchRelocationKind::jump26) {
            out.error = indexed_error(index, "unknown relocation kind");
            return out;
        }
        if ((in.place_offset & 3u) != 0) {
            out.error = indexed_error(index, "instruction place is not 4-byte aligned");
            return out;
        }
        if (in.place_offset > section.size() || 4 > section.size() - in.place_offset) {
            out.error = indexed_error(index, "4-byte instruction does not fit section");
            return out;
        }
        if (have_previous && in.place_offset < previous_end) {
            out.error = indexed_error(index, "patch overlaps another relocation");
            return out;
        }
        const auto offset = static_cast<std::size_t>(in.place_offset);
        const std::uint32_t original = read_word(section, offset);
        const std::uint32_t expected = in.kind == AArch64BranchRelocationKind::call26
            ? kCallOpcode : kJumpOpcode;
        if ((original & kOpcodeMask) != expected) {
            out.error = indexed_error(index, in.kind == AArch64BranchRelocationKind::call26
                ? "instruction is not BL (CALL26)" : "instruction is not B (JUMP26)");
            return out;
        }
        ordered.push_back(in);
        originals.push_back(original);
        out.value.input_indices.push_back(index);
        previous_end = in.place_offset + 4;
        have_previous = true;
    }
    if (ordered.empty()) return out;

    Allocation d_inputs, d_originals, d_patches, d_statuses;
    const std::size_t count = ordered.size();
    if (!cuda_ok(cudaMalloc(&d_inputs.pointer, count * sizeof(ordered[0])), "allocate branch relocations", out.error) ||
        !cuda_ok(cudaMalloc(&d_originals.pointer, count * sizeof(originals[0])), "allocate branch instructions", out.error) ||
        !cuda_ok(cudaMalloc(&d_patches.pointer, count * sizeof(BytePatch)), "allocate branch patches", out.error) ||
        !cuda_ok(cudaMalloc(&d_statuses.pointer, count * sizeof(Status)), "allocate branch status", out.error) ||
        !cuda_ok(cudaMemcpy(d_inputs.pointer, ordered.data(), count * sizeof(ordered[0]), cudaMemcpyHostToDevice), "upload branch relocations", out.error) ||
        !cuda_ok(cudaMemcpy(d_originals.pointer, originals.data(), count * sizeof(originals[0]), cudaMemcpyHostToDevice), "upload branch instructions", out.error)) {
        out.value = {};
        return out;
    }
    constexpr unsigned threads = 256;
    const unsigned blocks = static_cast<unsigned>(std::min<std::size_t>((count + threads - 1) / threads, 65535));
    branch_kernel<<<blocks, threads>>>(static_cast<AArch64BranchRelocationInput*>(d_inputs.pointer),
        static_cast<std::uint32_t*>(d_originals.pointer), static_cast<BytePatch*>(d_patches.pointer),
        static_cast<Status*>(d_statuses.pointer), count, section_address);
    if (!cuda_ok(cudaGetLastError(), "launch branch relocation kernel", out.error)) {
        out.value = {};
        return out;
    }

    std::vector<Status> statuses(count);
    out.value.patches.resize(count);
    if (!cuda_ok(cudaMemcpy(statuses.data(), d_statuses.pointer, count * sizeof(Status), cudaMemcpyDeviceToHost), "download branch status", out.error) ||
        !cuda_ok(cudaMemcpy(out.value.patches.data(), d_patches.pointer, count * sizeof(BytePatch), cudaMemcpyDeviceToHost), "download branch patches", out.error)) {
        out.value = {};
        return out;
    }
    for (std::size_t i = 0; i < statuses.size(); ++i) {
        if (statuses[i] != Status::ok) {
            out.error = indexed_error(out.value.input_indices[i], status_message(statuses[i]));
            out.value = {};
            return out;
        }
    }
    return out;
}

bool apply_aarch64_branch_relocations_gpu(
    std::vector<std::uint8_t>& section,
    const std::vector<AArch64BranchRelocationInput>& inputs,
    std::uint64_t section_address, std::string& error)
{
    error.clear();
    auto outcome = relocate_aarch64_branches_gpu(inputs, section, section_address);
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

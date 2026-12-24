#include "link_symbols.hpp"
#include <unordered_set>
#include <utility>

namespace cxc { namespace gpu_compile {

bool valid_link_candidates(const std::vector<LinkCandidate>& candidates, std::string& error) {
    error.clear();
    for (const auto& c : candidates) {
        switch (c.binding) {
        case LinkBinding::strong:
        case LinkBinding::weak:
        case LinkBinding::undefined:
            break;
        case LinkBinding::common:
            if (!c.alignment || (c.alignment & (c.alignment - 1))) {
                error = "common alignment must be a nonzero power of two";
                return false;
            }
            break;
        default:
            error = "invalid link binding";
            return false;
        }
    }
    return true;
}

Outcome<std::vector<LinkResult>> link_symbols_cpu(const std::vector<LinkCandidate>& candidates) {
    Outcome<std::vector<LinkResult>> out;
    if (!valid_link_candidates(candidates, out.error)) return out;
    std::unordered_set<std::uint32_t> seen;
    for (const auto& c : candidates) {
        if (seen.insert(c.name_id).second)
            out.value.push_back(link_symbol_one(candidates.data(), candidates.size(), c.name_id));
    }
    return out;
}

// Normal CUDA products define CXC_GPU_CUDA. Standalone stage builds may
// also select just the symbol kernel with CXC_LINK_SYMBOLS_CUDA.
#if !defined(CXC_GPU_CUDA) && !defined(CXC_LINK_SYMBOLS_CUDA)
bool link_cuda_built() noexcept { return false; }
Outcome<std::vector<LinkResult>> link_symbols_gpu(const std::vector<LinkCandidate>&) {
    Outcome<std::vector<LinkResult>> out;
    out.used = Device::gpu;
    out.error = "CUDA link symbols backend was not built";
    return out;
}
#endif

Outcome<LinkStage> link_symbols(std::vector<LinkCandidate> candidates, Device requested) {
    Outcome<LinkStage> out;
    if (requested != Device::cpu && requested != Device::gpu && requested != Device::automatic) {
        out.error = "invalid link device";
        return out;
    }
    Outcome<std::vector<LinkResult>> selected;
    if (requested == Device::gpu || (requested == Device::automatic && link_cuda_built())) {
        selected = link_symbols_gpu(candidates);
        if (!selected && requested == Device::automatic)
            selected = link_symbols_cpu(candidates);
    } else {
        selected = link_symbols_cpu(candidates);
    }
    out.used = selected.used;
    if (!selected) {
        out.error = std::move(selected.error);
        return out;
    }
    out.value.candidates = std::move(candidates);
    out.value.results = std::move(selected.value);
    return out;
}

} } // namespace cxc::gpu_compile

#pragma once
#include "stages.hpp"
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#if defined(__CUDACC__)
#define CXC_LINK_HD __host__ __device__
#else
#define CXC_LINK_HD
#endif

namespace cxc { namespace gpu_compile {

enum class LinkBinding : std::uint8_t { strong, weak, common, undefined };
enum class LinkState : std::uint8_t {
    strong, weak, common, unresolved_weak, unresolved_strong, conflict
};

// IDs are compiler-resolved. Object and symbol IDs identify the source record.
struct LinkCandidate {
    std::uint32_t name_id = 0;
    std::uint32_t object_id = 0;
    std::uint32_t symbol_id = 0;
    LinkBinding binding = LinkBinding::undefined;
    bool weak_reference = false; // meaningful for undefined records only
    std::uint64_t size = 0;
    std::uint64_t alignment = 1; // common alignment is a nonzero power of two
};

constexpr std::uint64_t no_link_candidate = ~std::uint64_t(0);
struct LinkResult {
    std::uint32_t name_id = 0;
    LinkState state = LinkState::unresolved_strong;
    std::uint64_t selected = no_link_candidate; // index into the owning input
    std::uint64_t conflicting = no_link_candidate; // second strong definition
    std::uint64_t common_size = 0;
    std::uint64_t common_alignment = 1;
    bool explicit_zero = false; // unresolved weak reference
};

// One name per invocation. Equal-priority candidates retain input order.
// Selection precedence is strong, common, weak, then undefined.
CXC_LINK_HD inline LinkResult link_symbol_one(const LinkCandidate* candidates,
        std::size_t count, std::uint32_t name_id) noexcept {
    LinkResult r{};
    r.name_id = name_id;
    std::uint64_t strong = no_link_candidate, common = no_link_candidate;
    std::uint64_t weak = no_link_candidate;
    bool strong_ref = false;
    for (std::size_t i = 0; i < count; ++i) {
        const LinkCandidate& c = candidates[i];
        if (c.name_id != name_id) continue;
        const auto index = static_cast<std::uint64_t>(i);
        switch (c.binding) {
        case LinkBinding::strong:
            if (strong == no_link_candidate) strong = index;
            else if (r.conflicting == no_link_candidate) r.conflicting = index;
            break;
        case LinkBinding::common:
            if (common == no_link_candidate) common = index;
            if (c.size > r.common_size) r.common_size = c.size;
            if (c.alignment > r.common_alignment) r.common_alignment = c.alignment;
            break;
        case LinkBinding::weak:
            if (weak == no_link_candidate) weak = index;
            break;
        case LinkBinding::undefined:
            if (!c.weak_reference) strong_ref = true;
            break;
        }
    }
    if (strong != no_link_candidate) {
        r.selected = strong;
        r.state = r.conflicting == no_link_candidate ? LinkState::strong : LinkState::conflict;
    } else if (common != no_link_candidate) {
        r.selected = common;
        r.state = LinkState::common;
        return r;
    } else if (weak != no_link_candidate) {
        r.selected = weak;
        r.state = LinkState::weak;
    } else if (!strong_ref) {
        r.state = LinkState::unresolved_weak;
        r.explicit_zero = true;
    }
    r.common_size = 0;
    r.common_alignment = 1;
    return r;
}

// Owns both input records and results. Results follow first occurrence of each
// name in candidates. A common result describes an allocation of the coalesced
// size/alignment. Selected indices remain valid while candidates is unchanged.
struct LinkStage {
    std::vector<LinkCandidate> candidates;
    std::vector<LinkResult> results;
};

bool valid_link_candidates(const std::vector<LinkCandidate>&, std::string& error);
bool link_cuda_built() noexcept;
Outcome<std::vector<LinkResult>> link_symbols_cpu(const std::vector<LinkCandidate>&);
Outcome<std::vector<LinkResult>> link_symbols_gpu(const std::vector<LinkCandidate>&);
Outcome<LinkStage> link_symbols(std::vector<LinkCandidate>, Device requested = Device::automatic);

} } // namespace cxc::gpu_compile
#undef CXC_LINK_HD

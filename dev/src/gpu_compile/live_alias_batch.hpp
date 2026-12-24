#pragma once

#include "stages.hpp"

#include <cstdint>
#include <limits>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// IDs are supplied by the caller. No ownership or source-language borrow
// information is inferred from an origin ID.
constexpr std::uint32_t kUnknownAliasOrigin =
    (std::numeric_limits<std::uint32_t>::max)();
constexpr std::uint8_t kAliasLiveAcross = 1u;

struct AliasSource {
    std::uint32_t instruction = kUnknownAliasOrigin;
    std::uint64_t byte_offset = 0;
    std::string file;
    std::uint32_t line = 0;
    std::uint32_t column = 0;
};

struct LiveAliasPointer {
    std::uint32_t point = 0;
    std::uint32_t temporary = kUnknownAliasOrigin;
    // A local slot ID or kUnknownAliasOrigin. Multiple possible origins
    // may be supplied as separate rows for the same temporary and point.
    std::uint32_t origin = kUnknownAliasOrigin;
    std::uint8_t liveness = 0;
    AliasSource source;
};

enum class AliasEffectKind : std::uint8_t {
    none, local_write, uncertain_write, call_write, unknown_call
};

struct LiveAliasEffect {
    std::uint32_t point = 0;
    AliasEffectKind kind = AliasEffectKind::none;
    // A local slot ID or kUnknownAliasOrigin. An uncertain write or
    // unknown call always affects all origins regardless of this field.
    std::uint32_t origin = kUnknownAliasOrigin;
    AliasSource source;
};

struct LiveAliasCandidate {
    std::uint32_t pointer_index = 0;
    std::uint32_t effect_index = 0;
    LiveAliasPointer pointer;
    LiveAliasEffect effect;
};

struct LiveAliasBatchResult {
    std::vector<LiveAliasCandidate> candidates;
    // Number of matching pairs before applying the output limit.
    std::uint64_t total_candidates = 0;
    bool truncated = false;
};

// Match live-across pointers against effects at the same caller-defined point.
// Unknown origins overlap any origin. Results are ordered by pointer index,
// then effect index. The limit bounds returned pairs, including when zero.
// A candidate is advisory and does not establish source-level ownership.
Outcome<LiveAliasBatchResult> evaluate_live_alias_batch(
    const std::vector<LiveAliasPointer>& pointers,
    const std::vector<LiveAliasEffect>& effects,
    Device requested, std::uint64_t maximum_candidates);

bool live_alias_gpu_available() noexcept;

namespace alias_detail {
// Trivially copyable device input. Source metadata remains on the host.
struct Pointer {
    std::uint32_t point, origin;
    std::uint8_t liveness;
};
struct Effect {
    std::uint32_t point, origin;
    AliasEffectKind kind;
};
struct Pair {
    std::uint32_t pointer, effect;
};
struct RawBatch {
    std::vector<std::uint64_t> offsets;
    std::vector<Pair> pairs;
    std::uint64_t total = 0;
};

#if defined(__CUDACC__)
__host__ __device__
#endif
inline bool matches(const Pointer& p, const Effect& e) {
    if (!(p.liveness & kAliasLiveAcross) || p.point != e.point ||
        e.kind == AliasEffectKind::none) return false;
    if (e.kind == AliasEffectKind::uncertain_write ||
        e.kind == AliasEffectKind::unknown_call) return true;
    return p.origin == kUnknownAliasOrigin || e.origin == kUnknownAliasOrigin ||
           p.origin == e.origin;
}

// Shared deterministic allocation plan. Counts are in pointer order.
RawBatch plan(const std::vector<std::uint64_t>& counts, std::uint64_t limit);
Outcome<RawBatch> evaluate_gpu(const std::vector<Pointer>&,
                               const std::vector<Effect>&, std::uint64_t);
} // namespace alias_detail

} } // namespace cxc::gpu_compile

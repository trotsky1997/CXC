#include "live_alias_batch.hpp"

#include <algorithm>
#include <exception>
#include <limits>
#include <stdexcept>
#include <utility>

namespace cxc { namespace gpu_compile {
namespace alias_detail {

RawBatch plan(const std::vector<std::uint64_t>& counts, std::uint64_t limit) {
    RawBatch result;
    result.offsets.reserve(counts.size() + 1);
    result.offsets.push_back(0);
    std::uint64_t retained = 0;
    for (const auto count : counts) {
        if (count > (std::numeric_limits<std::uint64_t>::max)() - result.total)
            throw std::length_error("alias candidate count overflow");
        result.total += count;
        const auto room = limit - retained;
        retained += count < room ? count : room;
        result.offsets.push_back(retained);
    }
    if (retained > result.pairs.max_size())
        throw std::length_error("alias candidate output too large");
    result.pairs.resize(static_cast<std::size_t>(retained));
    return result;
}

static Outcome<RawBatch> evaluate_cpu(const std::vector<Pointer>& pointers,
                                     const std::vector<Effect>& effects,
                                     std::uint64_t limit) {
    Outcome<RawBatch> out;
    std::vector<std::uint64_t> counts(pointers.size(), 0);
    for (std::size_t i = 0; i < pointers.size(); ++i)
        for (const auto& effect : effects)
            if (matches(pointers[i], effect)) ++counts[i];
    out.value = plan(counts, limit);
    for (std::size_t i = 0; i < pointers.size(); ++i) {
        auto pos = out.value.offsets[i];
        const auto end = out.value.offsets[i + 1];
        for (std::size_t j = 0; j < effects.size() && pos < end; ++j) {
            if (matches(pointers[i], effects[j]))
                out.value.pairs[static_cast<std::size_t>(pos++)] =
                    Pair{static_cast<std::uint32_t>(i), static_cast<std::uint32_t>(j)};
        }
    }
    return out;
}

#if !defined(CXC_LIVE_ALIAS_CUDA) && !defined(CXC_GPU_CUDA)
Outcome<RawBatch> evaluate_gpu(const std::vector<Pointer>&,
                               const std::vector<Effect>&, std::uint64_t) {
    Outcome<RawBatch> out;
    out.error = "live alias CUDA backend was not built";
    return out;
}
#endif
} // namespace alias_detail

#if !defined(CXC_LIVE_ALIAS_CUDA) && !defined(CXC_GPU_CUDA)
bool live_alias_gpu_available() noexcept { return false; }
#endif

Outcome<LiveAliasBatchResult> evaluate_live_alias_batch(
    const std::vector<LiveAliasPointer>& pointers,
    const std::vector<LiveAliasEffect>& effects,
    Device requested, std::uint64_t maximum_candidates) {
    Outcome<LiveAliasBatchResult> out;
    if (requested != Device::cpu && requested != Device::gpu &&
        requested != Device::automatic) {
        out.error = "invalid alias device";
        return out;
    }
    const auto max_id = (std::numeric_limits<std::uint32_t>::max)();
    if (pointers.size() > max_id || effects.size() > max_id) {
        out.error = "alias input exceeds 32-bit index space";
        return out;
    }
    for (const auto& p : pointers) {
        if ((p.liveness & ~kAliasLiveAcross) != 0) {
            out.error = "unsupported alias liveness bits";
            return out;
        }
    }
    for (const auto& e : effects) {
        switch (e.kind) {
        case AliasEffectKind::none:
        case AliasEffectKind::local_write:
        case AliasEffectKind::uncertain_write:
        case AliasEffectKind::call_write:
        case AliasEffectKind::unknown_call: break;
        default:
            out.error = "invalid alias effect kind";
            return out;
        }
    }
    try {
        std::vector<alias_detail::Pointer> ps;
        std::vector<alias_detail::Effect> es;
        ps.reserve(pointers.size());
        es.reserve(effects.size());
        for (const auto& p : pointers) ps.push_back({p.point, p.origin, p.liveness});
        for (const auto& e : effects) es.push_back({e.point, e.origin, e.kind});
        const bool gpu = requested == Device::gpu ||
            (requested == Device::automatic && live_alias_gpu_available());
        if (gpu && !live_alias_gpu_available()) {
            out.error = "live alias CUDA device unavailable";
            return out;
        }
        out.used = gpu ? Device::gpu : Device::cpu;
        auto raw = gpu ? alias_detail::evaluate_gpu(ps, es, maximum_candidates)
                       : alias_detail::evaluate_cpu(ps, es, maximum_candidates);
        if (!raw) {
            out.error = std::move(raw.error);
            return out;
        }
        out.value.total_candidates = raw.value.total;
        out.value.truncated = raw.value.total > raw.value.pairs.size();
        out.value.candidates.reserve(raw.value.pairs.size());
        for (const auto pair : raw.value.pairs) {
            out.value.candidates.push_back({pair.pointer, pair.effect,
                pointers[pair.pointer], effects[pair.effect]});
        }
    } catch (const std::exception& e) {
        out.value = {};
        out.error = e.what();
    }
    return out;
}

} } // namespace cxc::gpu_compile

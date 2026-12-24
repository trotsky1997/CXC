#include "../native/link/gpu_symbols.h"
#include "link_symbols.hpp"

#include <utility>

namespace native {
namespace link {
namespace {

namespace stage = ::cxc::gpu_compile;

bool to_stage_device(RelocationDevice device, stage::Device& out)
{
    switch (device) {
    case RelocationDevice::cpu: out = stage::Device::cpu; return true;
    case RelocationDevice::gpu: out = stage::Device::gpu; return true;
    case RelocationDevice::automatic: out = stage::Device::automatic; return true;
    }
    return false;
}

bool from_stage_device(stage::Device device, RelocationDevice& out)
{
    switch (device) {
    case stage::Device::cpu: out = RelocationDevice::cpu; return true;
    case stage::Device::gpu: out = RelocationDevice::gpu; return true;
    case stage::Device::automatic: out = RelocationDevice::automatic; return true;
    }
    return false;
}

bool to_stage_binding(SymbolBinding binding, stage::LinkBinding& out)
{
    switch (binding) {
    case SymbolBinding::strong: out = stage::LinkBinding::strong; return true;
    case SymbolBinding::weak: out = stage::LinkBinding::weak; return true;
    case SymbolBinding::common: out = stage::LinkBinding::common; return true;
    case SymbolBinding::undefined: out = stage::LinkBinding::undefined; return true;
    }
    return false;
}

bool from_stage_state(stage::LinkState state, SymbolState& out)
{
    switch (state) {
    case stage::LinkState::strong: out = SymbolState::strong; return true;
    case stage::LinkState::weak: out = SymbolState::weak; return true;
    case stage::LinkState::common: out = SymbolState::common; return true;
    case stage::LinkState::unresolved_weak: out = SymbolState::unresolved_weak; return true;
    case stage::LinkState::unresolved_strong: out = SymbolState::unresolved_strong; return true;
    case stage::LinkState::conflict: out = SymbolState::conflict; return true;
    }
    return false;
}

} // namespace

NativeSymbolResult resolve_native_symbols(
    const std::vector<ResolvedSymbolCandidate>& candidates,
    RelocationDevice requested)
{
    NativeSymbolResult result;
    stage::Device device;
    if (!to_stage_device(requested, device)) {
        result.error = "invalid symbol device";
        return result;
    }

    std::vector<stage::LinkCandidate> inputs;
    inputs.reserve(candidates.size());
    for (const auto& candidate : candidates) {
        stage::LinkCandidate input;
        if (!to_stage_binding(candidate.binding, input.binding)) {
            result.error = "invalid symbol binding";
            return result;
        }
        input.name_id = candidate.name_id;
        input.object_id = candidate.object_id;
        input.symbol_id = candidate.symbol_id;
        input.weak_reference = candidate.weak_reference;
        input.size = candidate.size;
        input.alignment = candidate.alignment;
        inputs.push_back(input);
    }

    // The stage owns device selection, validation and automatic fallback.
    auto outcome = stage::link_symbols(std::move(inputs), device);
    if (!from_stage_device(outcome.used, result.used)) {
        result.error = "invalid link stage device";
        return result;
    }
    if (!outcome) {
        result.error = std::move(outcome.error);
        if (result.error.empty()) result.error = "symbol linking failed";
        return result;
    }

    std::vector<NativeSymbolResolution> resolutions;
    resolutions.reserve(outcome.value.results.size());
    for (const auto& linked : outcome.value.results) {
        NativeSymbolResolution resolution;
        if (!from_stage_state(linked.state, resolution.state)) {
            result.error = "invalid link stage state";
            return result;
        }
        resolution.name_id = linked.name_id;
        resolution.selected = linked.selected;
        resolution.conflicting = linked.conflicting;
        resolution.common_size = linked.common_size;
        resolution.common_alignment = linked.common_alignment;
        resolution.explicit_zero = linked.explicit_zero;
        resolutions.push_back(resolution);
    }
    result.candidates = candidates;
    result.resolutions = std::move(resolutions);
    return result;
}

} // namespace link
} // namespace native

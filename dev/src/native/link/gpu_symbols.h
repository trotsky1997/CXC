#pragma once

#include "gpu_relocations.h"
#include <cstdint>
#include <string>
#include <vector>

namespace native {
namespace link {

enum class SymbolBinding : std::uint8_t { strong, weak, common, undefined };
enum class SymbolState : std::uint8_t {
    strong, weak, common, unresolved_weak, unresolved_strong, conflict
};

// IDs are resolved by the caller. Common alignment must be a nonzero power of two.
struct ResolvedSymbolCandidate {
    std::uint32_t name_id = 0;
    std::uint32_t object_id = 0;
    std::uint32_t symbol_id = 0;
    SymbolBinding binding = SymbolBinding::undefined;
    bool weak_reference = false;
    std::uint64_t size = 0;
    std::uint64_t alignment = 1;
};

constexpr std::uint64_t no_symbol_candidate = ~std::uint64_t(0);

struct NativeSymbolResolution {
    std::uint32_t name_id = 0;
    SymbolState state = SymbolState::unresolved_strong;
    std::uint64_t selected = no_symbol_candidate;
    std::uint64_t conflicting = no_symbol_candidate;
    std::uint64_t common_size = 0;
    std::uint64_t common_alignment = 1;
    bool explicit_zero = false;
};

struct NativeSymbolResult {
    RelocationDevice used = RelocationDevice::cpu;
    // Indices in resolutions refer to this original input order.
    std::vector<ResolvedSymbolCandidate> candidates;
    std::vector<NativeSymbolResolution> resolutions;
    std::string error;
    explicit operator bool() const noexcept { return error.empty(); }
};

// Resolve one result per name in first-seen order. Conflicts and unresolved
// references are represented by state. Invalid inputs and device failures
// produce an error. Automatic selection follows the link stage's fallback policy.
NativeSymbolResult resolve_native_symbols(
    const std::vector<ResolvedSymbolCandidate>& candidates,
    RelocationDevice requested = RelocationDevice::automatic);

} // namespace link
} // namespace native

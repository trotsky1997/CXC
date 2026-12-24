#pragma once

#include "../native/link/gpu_symbols.h"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace native { namespace link {

// Material supplied by the native object reader. IDs are original reader IDs.
// The caller supplies globally interned name IDs across all input objects.
enum class NativeSymbolLocation : std::uint8_t { none, section, absolute };

struct NativeSymbolMaterial {
    std::uint32_t symbol_id = 0;
    std::uint32_t name_id = 0;
    SymbolBinding binding = SymbolBinding::undefined;
    bool weak_reference = false;
    std::uint64_t size = 0;
    std::uint64_t alignment = 1;
    NativeSymbolLocation location = NativeSymbolLocation::none;
    std::uint32_t section_id = 0;
};

struct NativeObjectMaterial {
    std::uint32_t object_id = 0;
    std::vector<std::uint32_t> section_ids;
    std::vector<NativeSymbolMaterial> symbols;
    // Archive extraction is decided by the archive stage before this call.
    bool archive_member = false;
    std::uint32_t member_id = 0;
    bool extracted = false;
};

struct NativeSymbolOrigin {
    std::uint32_t object_id = 0;
    std::uint32_t symbol_id = 0;
    NativeSymbolLocation location = NativeSymbolLocation::none;
    std::uint32_t section_id = 0;
    bool archive_member = false;
    std::uint32_t member_id = 0;
};

struct NativeSymbolBatchLimits {
    std::size_t objects = 4096;
    std::size_t sections = 65536;
    std::size_t symbols = 65536;
};

struct NativeCrossObjectSymbols {
    NativeSymbolResult linked;
    // One origin per linked.candidates entry, in exactly the same order.
    // Resolution indices address both vectors. Unextracted members have no entries.
    std::vector<NativeSymbolOrigin> origins;
    std::string error;
    explicit operator bool() const noexcept { return error.empty(); }
};

// Owns all returned records. Input object and symbol order determines tie breaks.
// Only global link-visible symbols belong in symbols. Local symbols, relocation
// application, archive extraction and platform-specific visibility rules are outside
// this adapter. Unsupported locations and inconsistent identities are rejected.
// Caller integration: after archive extraction, pass the ordered native material
// list and requested device here. Report linked.resolutions using origins at
// selected/conflicting indices when they differ from no_symbol_candidate.
// Keep this result alive while consuming those indices. A successful call may
// still contain conflict or unresolved_strong states, which the linker must handle.
NativeCrossObjectSymbols resolve_native_cross_object_symbols(
    const std::vector<NativeObjectMaterial>& objects,
    RelocationDevice requested = RelocationDevice::automatic,
    NativeSymbolBatchLimits limits = {});

} } // namespace native::link

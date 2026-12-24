#pragma once

#include "native_cross_object_symbol_batches.hpp"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace native { namespace link {

// All indices address the supplied in-memory records. Archive member order is
// the order of object indices in NativeArchiveMaterial::members.
struct NativeArchiveMaterial {
    std::vector<std::size_t> members;
};

enum class NativeLinkInputKind : std::uint8_t { object, archive, unsupported };
struct NativeLinkInput {
    NativeLinkInputKind kind = NativeLinkInputKind::unsupported;
    std::size_t index = 0;
};

enum class NativeLinkGroupKind : std::uint8_t { sequence, rescan, unsupported };
struct NativeLinkGroup {
    NativeLinkGroupKind kind = NativeLinkGroupKind::sequence;
    std::vector<NativeLinkInput> inputs;
};

struct NativeArchiveInputs {
    // Reader IDs must be globally unique per object. Symbol name IDs must be
    // globally interned. Each archive member belongs to exactly one archive.
    // Archive flags are assigned by the planner from the archive table.
    std::vector<NativeObjectMaterial> objects;
    std::vector<NativeArchiveMaterial> archives;
    // Groups and their inputs are in original command-line order. A sequence
    // visits inputs once. A rescan repeats its archives until no member is added.
    std::vector<NativeLinkGroup> groups;
};

struct NativeArchiveExtraction {
    std::size_t archive_index = 0;
    std::size_t member_position = 0;
    std::size_t object_index = 0;
    std::uint32_t member_id = 0;
    std::uint32_t trigger_name_id = 0;
    bool replaces_common = false;
};

struct NativeArchivePlan {
    // Object copies in actual inclusion order, with archive flags set. Only
    // directly included objects and extracted members appear here.
    std::vector<NativeObjectMaterial> objects;
    std::vector<NativeArchiveExtraction> extractions;
    // Owns the final candidates and origins. Check resolution states before
    // applying relocations even when the plan itself succeeds.
    NativeCrossObjectSymbols symbols;
    std::string error;
    explicit operator bool() const noexcept { return error.empty(); }
};

// Explicit, in-memory archive extraction. Strong undefined references pull the
// first eligible definition in archive order. Weak undefined references never
// pull members. A common definition may pull a strong definition, but does not
// pull another common or weak definition. Existing weak definitions satisfy
// references. Unsupported input/group kinds and inconsistent identities fail
// the whole plan. Limits apply to the supplied object material, including
// unextracted members. No filesystem access is performed.
NativeArchivePlan plan_native_archive_resolution(
    const NativeArchiveInputs& inputs,
    RelocationDevice requested = RelocationDevice::automatic,
    NativeSymbolBatchLimits limits = {});

} } // namespace native::link

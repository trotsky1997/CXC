#pragma once

#include "native_archive_resolution.hpp"
#include "../native/object/coff_object.h"
#include <cstdint>
#include <string>
#include <vector>

namespace native { namespace link {

enum class CoffArchiveLinkInputKind : std::uint8_t { object, archive };

struct CoffArchiveLinkInput {
    CoffArchiveLinkInputKind kind = CoffArchiveLinkInputKind::object;
    std::string label;
    std::vector<std::uint8_t> image;
};

struct CoffArchiveLinkResult {
    // Object IDs in the plan index object_labels. Name IDs index names.
    std::vector<std::string> names;
    std::vector<std::string> object_labels;
    NativeArchivePlan plan;
    std::string error;
    explicit operator bool() const noexcept { return error.empty() && bool(plan); }
};

// Decode and plan inputs in command-line order. With rescan enabled, repeat
// archive selection across the input sequence until no further members enter.
// Unsupported archive members fail the entire operation, including members
// that would otherwise remain unselected. Labels are diagnostic names.
// On success, selected_objects receives the decoded objects in plan.objects
// order. On failure, the caller's output is unchanged.
CoffArchiveLinkResult plan_coff_archive_link(
    const std::vector<CoffArchiveLinkInput>& inputs, bool rescan,
    RelocationDevice requested = RelocationDevice::automatic,
    NativeSymbolBatchLimits limits = {},
    std::vector<object::ObjectFile>* selected_objects = nullptr);

} } // namespace native::link

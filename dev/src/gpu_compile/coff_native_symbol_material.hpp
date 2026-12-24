#pragma once

#include "native_cross_object_symbol_batches.hpp"
#include "../native/object/object_file.h"
#include <string>
#include <vector>

namespace native { namespace link {

// Object IDs are positions in the input vector. Symbol and section IDs are
// the original ObjectFile indices. Name IDs index names, with 0 reserved.
struct CoffNativeSymbolMaterialResult {
    std::vector<std::string> names;
    std::vector<NativeObjectMaterial> objects;
    NativeCrossObjectSymbols resolution;
    // Indexed by original object ID and original section ID, including slot 0.
    // True means the section belongs to a discarded group.
    std::vector<std::vector<bool>> discarded_sections;
    std::string error;
    explicit operator bool() const noexcept { return error.empty() && bool(resolution); }
};

// Convert ordered decoded AMD64 COFF objects and resolve their global symbols.
// Successful conversion can still contain unresolved or conflicting names in
// resolution.linked.resolutions. The caller must handle those states.
// Disable group selection when pre-planning archive extraction over inputs
// that have not yet been extracted.
CoffNativeSymbolMaterialResult resolve_coff_native_symbols(
    const std::vector<native::object::ObjectFile>& objects,
    RelocationDevice requested = RelocationDevice::automatic,
    NativeSymbolBatchLimits limits = {},
    bool select_groups = true);

} } // namespace native::link

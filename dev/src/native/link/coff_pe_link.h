#pragma once

#include "../object/object_file.h"
#include "../image/pe_imports.h"
#include "gpu_symbols.h"
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace native::link {

struct CoffPeImport {
    std::string iat_symbol;
    image::PeImportSymbol symbol;
    std::string function_symbol;
};

struct CoffPeLinkResult {
    std::vector<std::uint8_t> image;
    RelocationDevice used = RelocationDevice::cpu;
    std::size_t relocations = 0;
    std::string error;
    explicit operator bool() const noexcept { return error.empty(); }
};

CoffPeLinkResult link_coff_pe(const std::vector<object::ObjectFile>& objects,
                             std::string_view entry, RelocationDevice requested,
                             const std::vector<CoffPeImport>& imports = {});

} // namespace native::link

#pragma once

#include "native/image/pe_executable.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace native {
namespace image {

struct PeImportSymbol
{
    std::string dll;
    std::string name;
    std::uint16_t hint = 0;
    std::optional<std::uint16_t> ordinal;
};

struct PeImportSlot
{
    PeImportSymbol symbol;
    std::uint32_t iat_rva;
};

struct PeImportTable
{
    PeImageSection section;
    std::uint32_t directory_size;
    std::uint32_t iat_rva;
    std::uint32_t iat_size;
    std::vector<PeImportSlot> slots;
};

// Build AMD64 PE32+ imports. section_rva must be eight-byte aligned.
// Slots retain input order. DLL names are compared ASCII case-insensitively;
// export names are case-sensitive. Named and ordinal identities must be
// distinct within each DLL. Ordinal imports have an empty name and zero hint.
// On failure out is unchanged and error is set; on success error is cleared.
bool build_pe_imports(std::uint32_t section_rva,
                      const std::vector<PeImportSymbol>& symbols,
                      PeImportTable& out, std::string& error);

// Compatibility entry point for callers that only build named imports.
bool build_named_pe_imports(std::uint32_t section_rva,
                            const std::vector<PeImportSymbol>& symbols,
                            PeImportTable& out, std::string& error);

} // namespace image
} // namespace native

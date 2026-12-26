// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "native/image/executable_file.h"
#include "native/object/object_file.h"

namespace native::link {

// Observed independent model checks, not claims about source-language safety.
struct LinkInputValidationStats
{
    uint64_t objects = 0, sections = 0, symbols = 0, groups = 0;
    uint64_t relocations = 0, relocation_bytes = 0;
};

// The current CPU x86-64 static ELF link vocabulary, not a general ELF loader.
int x86_relocation_width(uint32_t type);
bool validate_x86_link_input(const object::ObjectFile& file, LinkInputValidationStats& stats,
    std::string& error);

// 'symbol' is the actual selected address, or actual GOT slot address for the
// GOTPCREL family. Full-width fixups preserve the ABI's 64-bit result; narrower
// representations must fit before truncation.
bool compute_x86_relocation(uint32_t type, uint64_t symbol, int64_t addend,
    uint64_t place, uint64_t got, unsigned& width, uint64_t& value);

// Verify the actual fixed static ELF header and program headers against the
// linker's placed image. Separate bounded reader from pure header validation
// so negative model tests need never publish or execute a malformed image.
bool validate_x86_link_image_header(const std::vector<uint8_t>& header,
    uint64_t file_bytes, const ExecutableLayout& layout, uint64_t entry,
    uint64_t text_bytes, uint64_t rodata_bytes, uint64_t data_bytes,
    uint64_t bss_bytes, std::string& error);
bool validate_x86_link_image(const std::string& path, const ExecutableLayout& layout,
    uint64_t entry, uint64_t text_bytes, uint64_t rodata_bytes, uint64_t data_bytes,
    uint64_t bss_bytes, uint64_t& executable_bytes, std::string& error);

} // namespace native::link

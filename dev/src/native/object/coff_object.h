#pragma once

#include "native/object/object_file.h"

namespace native {
namespace object {

// The internal relocation model also carries ELF relocation IDs. Keep the
// COFF-only image-relative address distinct from a 32-bit absolute address.
inline constexpr uint32_t R_COFF_AMD64_ADDR32NB = 0x10003;

// AMD64 COFF relocatable objects. On failure, out is unchanged.
bool encode_coff_object(const ObjectFile& object, std::vector<uint8_t>& out, std::string& error);
bool write_coff_object(const ObjectFile& object, const std::string& path, std::string& error);

// Recognizes a standard AMD64 relocatable COFF header.
bool is_coff_object(const std::vector<uint8_t>& image);

// On failure, out is unchanged. Relocation addends are extracted from the
// original section bytes, which remain intact.
bool decode_coff_object(const std::vector<uint8_t>& image, ObjectFile& out, std::string& error);
bool read_coff_object(const std::string& path, ObjectFile& out, std::string& error);

} // namespace object
} // namespace native

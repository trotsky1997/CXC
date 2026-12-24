#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace native {
namespace image {

inline constexpr std::uint64_t amd64_pe_image_base = 0x140000000ULL;

struct PeImageSection
{
    std::string name;
    std::uint32_t rva;
    std::uint32_t memory_size;
    std::uint32_t characteristics;
    std::vector<std::uint8_t> bytes;
};

struct PeImportDirectories
{
    std::uint32_t descriptor_rva = 0;
    std::uint32_t descriptor_size = 0;
    std::uint32_t iat_rva = 0;
    std::uint32_t iat_size = 0;
};

// Encode an AMD64 console image. Section RVAs and initialized bytes must
// already include all linker fixups. Optional DIR64 locations are RVAs of
// initialized eight-byte pointer slots. An empty list produces a fixed-base
// image. Optional import directories refer to already initialized .idata bytes.
// On failure output is left unchanged.
bool encode_amd64_pe(const std::vector<PeImageSection>& sections, std::uint32_t entry_rva,
                     std::vector<std::uint8_t>& output, std::string& error,
                     const std::vector<std::uint32_t>& dir64_locations = {},
                     const PeImportDirectories* imports = nullptr);

} // namespace image
} // namespace native

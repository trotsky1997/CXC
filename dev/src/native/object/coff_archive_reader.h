#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace native {
namespace object {

enum class CoffArchiveMemberKind { ordinary, short_import, unsupported };

struct CoffShortImport
{
    std::uint16_t machine = 0, ordinal_or_hint = 0;
    std::uint8_t import_type = 0, name_type = 0;
    std::string symbol, dll, export_as;
};

struct CoffArchiveMember
{
    std::string name;
    std::size_t header_offset = 0, payload_offset = 0;
    CoffArchiveMemberKind kind = CoffArchiveMemberKind::unsupported;
    std::vector<uint8_t> image;
    std::optional<CoffShortImport> short_import;
};

struct CoffArchive
{
    std::vector<CoffArchiveMember> members;
};

// Read a regular COFF archive. Member images own their bytes. On failure,
// out is unchanged and error describes the problem.
bool decode_coff_archive(const std::vector<uint8_t>& image, CoffArchive& out,
                         std::string& error);

} // namespace object
} // namespace native

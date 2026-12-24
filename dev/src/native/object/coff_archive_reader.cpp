#include "native/object/coff_archive_reader.h"
#include "native/object/coff_object.h"

#include <algorithm>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace native {
namespace object {
namespace {

const std::size_t kMagicSize = 8;
const std::size_t kHeaderSize = 60;
const std::size_t kShortImportHeaderSize = 20;

bool decimal(const uint8_t* p, std::size_t n, std::size_t& value)
{
    if (!n) return false;
    std::size_t v = 0;
    const std::size_t max = std::numeric_limits<std::size_t>::max();
    for (std::size_t i = 0; i < n; ++i)
    {
        if (p[i] < '0' || p[i] > '9') return false;
        const unsigned digit = p[i] - '0';
        if (v > (max - digit) / 10) return false;
        v = v * 10 + digit;
    }
    value = v;
    return true;
}

std::string header_name(const uint8_t* p)
{
    std::size_t n = 16;
    while (n && p[n - 1] == ' ') --n;
    return std::string(reinterpret_cast<const char*>(p), n);
}

bool fail(std::string& error, const std::string& message, std::size_t offset)
{
    error = "COFF archive: " + message + " at offset " + std::to_string(offset);
    return false;
}

struct Entry
{
    std::string name;
    std::size_t header;
    std::size_t payload;
    std::size_t size;
};

bool long_name(const std::vector<uint8_t>& image, const Entry& table,
               std::size_t offset, std::string& name)
{
    if (offset >= table.size) return false;
    const std::size_t start = table.payload + offset;
    const std::size_t end = table.payload + table.size;
    // References identify the start of an entry in the name table.
    if (offset && image[start - 1] != 0 && image[start - 1] != '\n') return false;
    std::size_t pos = start;
    while (pos < end && image[pos] != 0 && image[pos] != '\n') ++pos;
    if (pos == end) return false;
    std::size_t length = pos - start;
    if (image[pos] == '\n')
    {
        if (!length || image[pos - 1] != '/') return false;
        --length;
    }
    if (!length) return false;
    name.assign(reinterpret_cast<const char*>(image.data() + start), length);
    return true;
}

std::uint16_t read_u16(const std::vector<uint8_t>& image, std::size_t offset)
{
    return static_cast<std::uint16_t>(image[offset] |
        (static_cast<std::uint16_t>(image[offset + 1]) << 8));
}

std::uint32_t read_u32(const std::vector<uint8_t>& image, std::size_t offset)
{
    return static_cast<std::uint32_t>(image[offset]) |
        (static_cast<std::uint32_t>(image[offset + 1]) << 8) |
        (static_cast<std::uint32_t>(image[offset + 2]) << 16) |
        (static_cast<std::uint32_t>(image[offset + 3]) << 24);
}

bool import_string(const std::vector<uint8_t>& image, std::size_t& pos,
                   std::string& value)
{
    const std::size_t start = pos;
    while (pos < image.size() && image[pos] != 0) ++pos;
    if (pos == image.size() || pos == start) return false;
    value.assign(reinterpret_cast<const char*>(image.data() + start), pos - start);
    ++pos;
    return true;
}

bool decode_short_import(const std::vector<uint8_t>& image, CoffShortImport& out)
{
    // IMPORT_OBJECT_HEADER, version 0. The timestamp is not needed here.
    if (image.size() < kShortImportHeaderSize || read_u16(image, 0) != 0 ||
        read_u16(image, 2) != 0xffff || read_u16(image, 4) != 0)
        return false;
    if (read_u32(image, 12) != image.size() - kShortImportHeaderSize)
        return false;

    const std::uint16_t flags = read_u16(image, 18);
    const std::uint8_t import_type = static_cast<std::uint8_t>(flags & 3);
    const std::uint8_t name_type = static_cast<std::uint8_t>((flags >> 2) & 7);
    // IMPORT_OBJECT_CODE, DATA, CONST and the five defined name types.
    if ((flags & 0xffe0) != 0 || import_type > 2 || name_type > 4)
        return false;

    CoffShortImport decoded;
    decoded.machine = read_u16(image, 6);
    decoded.ordinal_or_hint = read_u16(image, 16);
    decoded.import_type = import_type;
    decoded.name_type = name_type;
    std::size_t pos = kShortImportHeaderSize;
    if (!import_string(image, pos, decoded.symbol) ||
        !import_string(image, pos, decoded.dll))
        return false;
    // IMPORT_OBJECT_NAME_EXPORTAS carries a third string.
    if (name_type == 4 && !import_string(image, pos, decoded.export_as))
        return false;
    if (pos != image.size()) return false;
    out = std::move(decoded);
    return true;
}

void classify(CoffArchiveMember& member)
{
    const std::vector<uint8_t>& image = member.image;
    // Anonymous COFF objects, including bigobj, share this signature.
    // Only a valid version 0 short import is supported here.
    if (image.size() >= 4 && read_u16(image, 0) == 0 && read_u16(image, 2) == 0xffff)
    {
        CoffShortImport decoded;
        if (decode_short_import(image, decoded))
        {
            member.short_import = std::move(decoded);
            member.kind = CoffArchiveMemberKind::short_import;
        }
        return;
    }
    if (is_coff_object(image)) member.kind = CoffArchiveMemberKind::ordinary;
}

} // namespace

bool decode_coff_archive(const std::vector<uint8_t>& image, CoffArchive& out,
                         std::string& error)
{
    static const uint8_t magic[] = {'!', '<', 'a', 'r', 'c', 'h', '>', '\n'};
    if (image.size() < kMagicSize || !std::equal(magic, magic + kMagicSize, image.begin()))
        return fail(error, "invalid or unsupported archive magic", 0);

    std::vector<Entry> entries;
    Entry table = {std::string(), 0, 0, 0};
    bool have_table = false;
    std::size_t pos = kMagicSize;
    while (pos < image.size())
    {
        if (image.size() - pos < kHeaderSize)
            return fail(error, "truncated member header", pos);
        const uint8_t* h = image.data() + pos;
        if (h[58] != '`' || h[59] != '\n')
            return fail(error, "invalid member header terminator", pos);
        std::string name = header_name(h);
        if (name.empty() || name.find('\0') != std::string::npos)
            return fail(error, "invalid member name", pos);
        std::size_t first = 48, last = 58;
        while (first < last && h[first] == ' ') ++first;
        while (last > first && h[last - 1] == ' ') --last;
        std::size_t size = 0;
        if (!decimal(h + first, last - first, size))
            return fail(error, "invalid member size", pos);
        const std::size_t payload = pos + kHeaderSize;
        if (size > image.size() - payload)
            return fail(error, "truncated member payload", pos);
        const std::size_t end = payload + size;
        if ((size & 1) && (end == image.size() || image[end] != '\n'))
            return fail(error, "missing or invalid member alignment padding", pos);
        Entry entry = {std::move(name), pos, payload, size};
        if (entry.name == "//")
        {
            if (have_table) return fail(error, "duplicate long-name table", pos);
            table = entry;
            have_table = true;
        }
        else if (entry.name != "/" && entry.name != "/SYM64/")
            entries.push_back(std::move(entry));
        pos = end + (size & 1);
    }

    CoffArchive decoded;
    decoded.members.reserve(entries.size());
    for (const Entry& entry : entries)
    {
        CoffArchiveMember member;
        member.header_offset = entry.header;
        member.payload_offset = entry.payload;
        std::size_t size = entry.size;
        const std::string& name = entry.name;
        if (name.compare(0, 3, "#1/") == 0)
        {
            std::size_t length = 0;
            if (!decimal(reinterpret_cast<const uint8_t*>(name.data() + 3), name.size() - 3, length) ||
                !length || length > size)
                return fail(error, "invalid extended name length", entry.header);
            std::size_t actual = length;
            while (actual && image[entry.payload + actual - 1] == 0) --actual;
            member.name.assign(reinterpret_cast<const char*>(image.data() + entry.payload), actual);
            if (member.name.empty() || member.name.find('\0') != std::string::npos)
                return fail(error, "invalid extended name", entry.header);
            member.payload_offset += length;
            size -= length;
        }
        else if (name[0] == '/')
        {
            std::size_t offset = 0;
            if (!have_table || !decimal(reinterpret_cast<const uint8_t*>(name.data() + 1), name.size() - 1, offset) ||
                !long_name(image, table, offset, member.name))
                return fail(error, "invalid long-name reference", entry.header);
        }
        else
        {
            member.name = name;
            if (member.name.back() == '/') member.name.pop_back();
            if (member.name.empty()) return fail(error, "empty member name", entry.header);
        }
        const std::size_t start = member.payload_offset;
        member.image.assign(image.begin() + start, image.begin() + start + size);
        classify(member);
        decoded.members.push_back(std::move(member));
    }
    out = std::move(decoded);
    error.clear();
    return true;
}

} // namespace object
} // namespace native

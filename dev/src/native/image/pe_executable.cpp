#include "native/image/pe_executable.h"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <utility>

namespace native {
namespace image {
namespace {

using std::uint8_t;
using std::uint16_t;
using std::uint32_t;
using std::uint64_t;

const uint32_t kSectionAlignment = 0x1000;
const uint32_t kFileAlignment = 0x200;
const uint32_t kPeOffset = 0x80;
const uint32_t kOptionalSize = 240;
const uint32_t kSectionHeaderSize = 40;
const uint32_t kHeadersEnd = kPeOffset + 4 + 20 + kOptionalSize;
const uint32_t kCode = 0x00000020;
const uint32_t kInitialized = 0x00000040;
const uint32_t kUninitialized = 0x00000080;
const uint32_t kDiscardable = 0x02000000;
const uint32_t kExecute = 0x20000000;
const uint32_t kRead = 0x40000000;
const uint32_t kWrite = 0x80000000;
const uint32_t kContentMask = kCode | kInitialized | kUninitialized;
const uint16_t kRelocsStripped = 0x0001;
const uint16_t kHighEntropyVa = 0x0020;
const uint16_t kDynamicBase = 0x0040;
const uint16_t kNxCompat = 0x0100;
const uint32_t kImportDirectory = 1;
const uint32_t kExceptionDirectory = 3;
const uint32_t kBaseRelocationDirectory = 5;
const uint32_t kIatDirectory = 12;
const uint32_t kImportDescriptorSize = 20;
const uint32_t kRuntimeFunctionSize = 12;
const uint32_t kPointerSize = 8;
const uint16_t kRelBasedAbsolute = 0;
const uint16_t kRelBasedDir64 = 10;

uint64_t align_up(uint64_t value, uint32_t alignment)
{
    return (value + alignment - 1) & ~static_cast<uint64_t>(alignment - 1);
}

void put(std::vector<uint8_t>& bytes, size_t offset, uint64_t value, unsigned width)
{
    for (unsigned i = 0; i < width; ++i)
        bytes[offset + i] = static_cast<uint8_t>(value >> (8 * i));
}

uint32_t get_u32(const std::vector<uint8_t>& bytes, size_t offset)
{
    uint32_t value = 0;
    for (unsigned i = 0; i < 4; ++i)
        value |= static_cast<uint32_t>(bytes[offset + i]) << (8 * i);
    return value;
}

bool fail(std::string& error, const std::string& message)
{
    error = "AMD64 PE: " + message;
    return false;
}

struct SectionLayout
{
    uint32_t raw_size;
    uint32_t raw_offset;
};

// Check actual initialized bytes, excluding virtual and file alignment padding.
bool import_range_in_idata(const std::vector<PeImageSection>& sections,
                           uint32_t rva, uint32_t size)
{
    for (const PeImageSection& section : sections)
    {
        const uint32_t flags = section.characteristics;
        if (section.name != ".idata" || (flags & kContentMask) != kInitialized ||
            !(flags & kWrite) || (flags & kExecute) || rva < section.rva)
            continue;
        const uint64_t offset = static_cast<uint64_t>(rva) - section.rva;
        if (offset <= section.bytes.size() && size <= section.bytes.size() - offset)
            return true;
    }
    return false;
}

bool validate_imports(const std::vector<PeImageSection>& sections,
                      const PeImportDirectories& imports, std::string& error)
{
    if (!imports.descriptor_rva || !imports.descriptor_size ||
        !imports.iat_rva || !imports.iat_size)
        return fail(error, "import directory ranges must be nonempty");
    if (imports.descriptor_rva % 4 || imports.descriptor_size % kImportDescriptorSize ||
        imports.iat_rva % kPointerSize || imports.iat_size % kPointerSize)
        return fail(error, "misaligned import directory ranges");

    const uint64_t descriptor_end = static_cast<uint64_t>(imports.descriptor_rva) + imports.descriptor_size;
    const uint64_t iat_end = static_cast<uint64_t>(imports.iat_rva) + imports.iat_size;
    if (imports.descriptor_rva < iat_end && imports.iat_rva < descriptor_end)
        return fail(error, "overlapping import directory ranges");
    if (!import_range_in_idata(sections, imports.descriptor_rva, imports.descriptor_size) ||
        !import_range_in_idata(sections, imports.iat_rva, imports.iat_size))
        return fail(error, "import directory range is outside initialized writable non-executable .idata bytes");
    return true;
}

// A runtime function range and its unwind header must be backed by actual
// initialized bytes. Section layout has already been validated.
bool exception_range_in_section(const std::vector<PeImageSection>& sections,
                                uint32_t rva, uint32_t size, bool code)
{
    for (const PeImageSection& section : sections)
    {
        const uint32_t flags = section.characteristics;
        if (!(flags & kRead) || (flags & kWrite) || rva < section.rva)
            continue;
        if (code ? (!(flags & kExecute) || (flags & kContentMask) != kCode)
                 : ((flags & kExecute) || (flags & kContentMask) != kInitialized))
            continue;
        const uint64_t offset = static_cast<uint64_t>(rva) - section.rva;
        if (offset <= section.bytes.size() && size <= section.bytes.size() - offset)
            return true;
    }
    return false;
}

bool find_exception_directory(const std::vector<PeImageSection>& sections,
                              const PeImageSection*& pdata, std::string& error)
{
    pdata = nullptr;
    for (const PeImageSection& section : sections)
    {
        if (section.name != ".pdata")
            continue;
        if (pdata)
            return fail(error, "duplicate .pdata section");
        pdata = &section;
        const uint32_t flags = section.characteristics;
        if ((flags & kContentMask) != kInitialized || !(flags & kRead) ||
            (flags & (kWrite | kExecute)))
            return fail(error, ".pdata must contain readable read-only non-executable initialized data");
        if (section.bytes.empty() || section.bytes.size() != section.memory_size ||
            section.bytes.size() % kRuntimeFunctionSize)
            return fail(error, ".pdata must contain complete initialized runtime function rows");
    }
    if (!pdata)
        return true;

    uint32_t previous_end = 0;
    for (size_t pos = 0; pos < pdata->bytes.size(); pos += kRuntimeFunctionSize)
    {
        const uint32_t begin = get_u32(pdata->bytes, pos);
        const uint32_t end = get_u32(pdata->bytes, pos + 4);
        const uint32_t unwind = get_u32(pdata->bytes, pos + 8);
        if (begin >= end || (pos && begin < previous_end))
            return fail(error, "invalid, unsorted or overlapping runtime function ranges");
        if (!exception_range_in_section(sections, begin, end - begin, true))
            return fail(error, "runtime function range is outside initialized executable code");
        if (!unwind || unwind % 4 || !exception_range_in_section(sections, unwind, 4, false))
            return fail(error, "unwind RVA is outside aligned initialized read-only data");
        previous_end = end;
    }
    return true;
}

// The caller has already validated section layout. Each slot must be wholly
// contained in the actual initialized bytes of one section.
bool make_relocations(const std::vector<PeImageSection>& sections,
                      const std::vector<uint32_t>& locations,
                      std::vector<uint8_t>& relocations, std::string& error)
{
    std::vector<uint32_t> sorted = locations;
    std::sort(sorted.begin(), sorted.end());
    for (size_t i = 0; i < sorted.size(); ++i)
    {
        const uint32_t location = sorted[i];
        if (i && static_cast<uint64_t>(location) < static_cast<uint64_t>(sorted[i - 1]) + 8)
            return fail(error, "duplicate or overlapping DIR64 slots");
        bool found = false;
        for (const PeImageSection& section : sections)
        {
            if (location < section.rva)
                continue;
            const uint64_t offset = static_cast<uint64_t>(location) - section.rva;
            if (offset <= section.bytes.size() && section.bytes.size() - offset >= 8)
            {
                found = true;
                break;
            }
        }
        if (!found)
            return fail(error, "DIR64 slot is outside initialized section bytes");
    }

    const uint64_t max_word = (std::numeric_limits<uint32_t>::max)();
    size_t first = 0;
    while (first < sorted.size())
    {
        const uint32_t page = sorted[first] & 0xfffff000u;
        size_t end = first + 1;
        while (end < sorted.size() && (sorted[end] & 0xfffff000u) == page)
            ++end;
        const size_t count = end - first;
        // At most 512 nonoverlapping eight-byte slots fit in a page.
        const size_t padded_count = count + (count & 1);
        const size_t block_size = 8 + padded_count * 2;
        if (relocations.size() > max_word - block_size ||
            block_size > relocations.max_size() - relocations.size())
            return fail(error, "relocation directory exceeds PE size limits");
        const size_t pos = relocations.size();
        relocations.resize(pos + block_size, 0);
        put(relocations, pos, page, 4);
        put(relocations, pos + 4, block_size, 4);
        for (size_t i = 0; i < count; ++i)
            put(relocations, pos + 8 + i * 2,
                (kRelBasedDir64 << 12) | (sorted[first + i] & 0xfff), 2);
        if (count & 1)
            put(relocations, pos + 8 + count * 2, kRelBasedAbsolute << 12, 2);
        first = end;
    }
    return true;
}

} // namespace

bool encode_amd64_pe(const std::vector<PeImageSection>& sections, uint32_t entry_rva,
                     std::vector<uint8_t>& output, std::string& error,
                     const std::vector<uint32_t>& dir64_locations,
                     const PeImportDirectories* imports)
{
    const bool have_relocations = !dir64_locations.empty();
    // Windows limits image section tables to 96 entries, including .reloc.
    if (sections.empty() || sections.size() > (have_relocations ? 95u : 96u))
        return fail(error, "invalid section count");

    const size_t section_count = sections.size() + (have_relocations ? 1 : 0);
    const uint64_t header_size = align_up(kHeadersEnd + section_count * kSectionHeaderSize, kFileAlignment);
    uint64_t file_end = header_size;
    uint64_t image_end = align_up(header_size, kSectionAlignment);
    uint64_t code_size = 0;
    uint64_t initialized_size = 0;
    uint64_t uninitialized_size = 0;
    uint32_t code_base = 0;
    bool have_code = false;
    bool entry_found = false;
    std::vector<SectionLayout> layout;
    layout.reserve(section_count);
    const uint64_t max_word = (std::numeric_limits<uint32_t>::max)();

    for (const PeImageSection& section : sections)
    {
        if (section.name.empty() || section.name.size() > 8 || section.name.find('\0') != std::string::npos)
            return fail(error, "section name must contain 1 to 8 non-NUL bytes");
        if (have_relocations && section.name == ".reloc")
            return fail(error, "section name conflicts with generated .reloc");
        if (!section.memory_size)
            return fail(error, "empty virtual section");
        if (section.rva % kSectionAlignment || section.rva < image_end)
            return fail(error, "sections must be aligned, sorted and nonoverlapping");
        if (section.bytes.size() > section.memory_size)
            return fail(error, "initialized bytes exceed virtual size");
        const uint32_t flags = section.characteristics;
        const uint32_t kind = flags & kContentMask;
        if (kind != kCode && kind != kInitialized && kind != kUninitialized)
            return fail(error, "section must have exactly one content type");
        if ((flags & kExecute) && (flags & kWrite))
            return fail(error, "writable executable section");
        if ((flags & kExecute) && kind != kCode)
            return fail(error, "executable section must contain code");
        if (kind == kUninitialized && !section.bytes.empty())
            return fail(error, "uninitialized section has file bytes");

        const uint64_t virtual_end = static_cast<uint64_t>(section.rva) + section.memory_size;
        image_end = align_up(virtual_end, kSectionAlignment);
        if (image_end > max_word)
            return fail(error, "virtual image exceeds 32-bit PE size");
        const uint64_t raw_size = align_up(section.bytes.size(), kFileAlignment);
        if (raw_size > max_word || file_end > max_word - raw_size)
            return fail(error, "file exceeds 32-bit PE offsets");
        layout.push_back({static_cast<uint32_t>(raw_size), raw_size ? static_cast<uint32_t>(file_end) : 0});
        file_end += raw_size;
        if (kind == kCode)
        {
            if (!have_code)
            {
                code_base = section.rva;
                have_code = true;
            }
            code_size += raw_size;
        }
        else if (kind == kInitialized)
            initialized_size += raw_size;
        else
            uninitialized_size += section.memory_size;
        if ((flags & kExecute) && entry_rva >= section.rva &&
            static_cast<uint64_t>(entry_rva) - section.rva < section.bytes.size())
            entry_found = true;
    }
    if (!entry_found)
        return fail(error, "entry RVA is outside initialized executable bytes");
    const PeImageSection* pdata = nullptr;
    if (!find_exception_directory(sections, pdata, error))
        return false;
    if (imports && !validate_imports(sections, *imports, error))
        return false;

    PeImageSection reloc_section;
    if (have_relocations)
    {
        reloc_section.name = ".reloc";
        reloc_section.characteristics = kInitialized | kRead | kDiscardable;
        if (!make_relocations(sections, dir64_locations, reloc_section.bytes, error))
            return false;
        const uint64_t reloc_size = reloc_section.bytes.size();
        const uint64_t raw_size = align_up(reloc_size, kFileAlignment);
        const uint64_t new_image_end = align_up(image_end + reloc_size, kSectionAlignment);
        if (new_image_end > max_word || raw_size > max_word || file_end > max_word - raw_size)
            return fail(error, "relocation section exceeds PE size limits");
        reloc_section.rva = static_cast<uint32_t>(image_end);
        reloc_section.memory_size = static_cast<uint32_t>(reloc_size);
        image_end = new_image_end;
        layout.push_back({static_cast<uint32_t>(raw_size), static_cast<uint32_t>(file_end)});
        file_end += raw_size;
        initialized_size += raw_size;
    }
    if (code_size > max_word || initialized_size > max_word || uninitialized_size > max_word ||
        file_end > (std::numeric_limits<size_t>::max)())
        return fail(error, "image size fields overflow");

    // Construct separately so all validation failures preserve the caller's buffer.
    std::vector<uint8_t> bytes(static_cast<size_t>(file_end), 0);
    put(bytes, 0, 0x5a4d, 2);
    put(bytes, 0x3c, kPeOffset, 4);
    put(bytes, kPeOffset, 0x00004550, 4);
    const size_t coff = kPeOffset + 4;
    put(bytes, coff, 0x8664, 2);
    put(bytes, coff + 2, section_count, 2);
    put(bytes, coff + 16, kOptionalSize, 2);
    put(bytes, coff + 18, 0x0022 | (have_relocations ? 0 : kRelocsStripped), 2);

    const size_t opt = coff + 20;
    put(bytes, opt, 0x20b, 2);
    put(bytes, opt + 4, code_size, 4);
    put(bytes, opt + 8, initialized_size, 4);
    put(bytes, opt + 12, uninitialized_size, 4);
    put(bytes, opt + 16, entry_rva, 4);
    put(bytes, opt + 20, code_base, 4);
    put(bytes, opt + 24, amd64_pe_image_base, 8);
    put(bytes, opt + 32, kSectionAlignment, 4);
    put(bytes, opt + 36, kFileAlignment, 4);
    put(bytes, opt + 40, 6, 2);
    put(bytes, opt + 48, 6, 2);
    put(bytes, opt + 56, image_end, 4);
    put(bytes, opt + 60, header_size, 4);
    put(bytes, opt + 68, 3, 2);
    put(bytes, opt + 70, kNxCompat | (have_relocations ? kDynamicBase | kHighEntropyVa : 0), 2);
    put(bytes, opt + 72, 0x100000, 8);
    put(bytes, opt + 80, 0x1000, 8);
    put(bytes, opt + 88, 0x100000, 8);
    put(bytes, opt + 96, 0x1000, 8);
    put(bytes, opt + 108, 16, 4);
    if (imports)
    {
        const size_t descriptors = opt + 112 + kImportDirectory * 8;
        const size_t iat = opt + 112 + kIatDirectory * 8;
        put(bytes, descriptors, imports->descriptor_rva, 4);
        put(bytes, descriptors + 4, imports->descriptor_size, 4);
        put(bytes, iat, imports->iat_rva, 4);
        put(bytes, iat + 4, imports->iat_size, 4);
    }
    if (pdata)
    {
        const size_t directory = opt + 112 + kExceptionDirectory * 8;
        put(bytes, directory, pdata->rva, 4);
        put(bytes, directory + 4, pdata->memory_size, 4);
    }
    if (have_relocations)
    {
        const size_t directory = opt + 112 + kBaseRelocationDirectory * 8;
        put(bytes, directory, reloc_section.rva, 4);
        put(bytes, directory + 4, reloc_section.memory_size, 4);
    }

    for (size_t i = 0; i < section_count; ++i)
    {
        const PeImageSection& section = i < sections.size() ? sections[i] : reloc_section;
        const size_t pos = kHeadersEnd + i * kSectionHeaderSize;
        std::copy(section.name.begin(), section.name.end(), bytes.begin() + pos);
        put(bytes, pos + 8, section.memory_size, 4);
        put(bytes, pos + 12, section.rva, 4);
        put(bytes, pos + 16, layout[i].raw_size, 4);
        put(bytes, pos + 20, layout[i].raw_offset, 4);
        put(bytes, pos + 36, section.characteristics, 4);
        if (!section.bytes.empty())
            std::copy(section.bytes.begin(), section.bytes.end(), bytes.begin() + layout[i].raw_offset);
    }
    output.swap(bytes);
    error.clear();
    return true;
}

} // namespace image
} // namespace native

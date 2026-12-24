#include "native/image/pe_executable.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace {

using native::image::PeImageSection;
using native::image::PeImportDirectories;
using native::image::encode_amd64_pe;
using std::uint8_t;
using std::uint32_t;
using std::uint64_t;

uint64_t read_le(const std::vector<uint8_t>& bytes, size_t offset, unsigned width)
{
    assert(offset <= bytes.size() && width <= bytes.size() - offset);
    uint64_t value = 0;
    for (unsigned i = 0; i < width; ++i)
        value |= static_cast<uint64_t>(bytes[offset + i]) << (8 * i);
    return value;
}

std::vector<PeImageSection> sample_sections()
{
    return {
        {".text", 0x1000, 3, 0x60000020u, {0x31, 0xc0, 0xc3}},
        {".data", 0x2000, 4, 0xc0000040u, {1, 2, 3, 4}},
        {".bss", 0x3000, 0x1234, 0xc0000080u, {}}
    };
}

void test_image()
{
    std::vector<uint8_t> output;
    std::string error = "old error";
    const bool ok = encode_amd64_pe(sample_sections(), 0x1001, output, error);
    assert(ok && error.empty());
    assert(output.size() == 0x600);
    assert(read_le(output, 0, 2) == 0x5a4d);
    const size_t pe = static_cast<size_t>(read_le(output, 0x3c, 4));
    assert(pe == 0x80 && read_le(output, pe, 4) == 0x4550);
    const size_t coff = pe + 4;
    assert(read_le(output, coff, 2) == 0x8664);
    assert(read_le(output, coff + 2, 2) == 3);
    assert(read_le(output, coff + 4, 4) == 0);
    assert(read_le(output, coff + 16, 2) == 240);
    assert(read_le(output, coff + 18, 2) == 0x23);
    const size_t opt = coff + 20;
    assert(read_le(output, opt, 2) == 0x20b);
    assert(read_le(output, opt + 4, 4) == 0x200);
    assert(read_le(output, opt + 8, 4) == 0x200);
    assert(read_le(output, opt + 12, 4) == 0x1234);
    assert(read_le(output, opt + 16, 4) == 0x1001);
    assert(read_le(output, opt + 24, 8) == 0x140000000ULL);
    assert(read_le(output, opt + 32, 4) == 0x1000);
    assert(read_le(output, opt + 36, 4) == 0x200);
    assert(read_le(output, opt + 56, 4) == 0x5000);
    assert(read_le(output, opt + 60, 4) == 0x200);
    assert(read_le(output, opt + 68, 2) == 3);
    assert(read_le(output, opt + 70, 2) == 0x100);
    assert(read_le(output, opt + 108, 4) == 16);
    for (size_t i = 0; i < 128; ++i)
        assert(output[opt + 112 + i] == 0);

    const size_t table = opt + 240;
    const size_t data = table + 40;
    const size_t bss = data + 40;
    assert(read_le(output, table, 4) == 0x7865742e);
    assert(read_le(output, table + 8, 4) == 3);
    assert(read_le(output, table + 12, 4) == 0x1000);
    assert(read_le(output, table + 16, 4) == 0x200);
    assert(read_le(output, table + 20, 4) == 0x200);
    assert(read_le(output, table + 36, 4) == 0x60000020u);
    assert(read_le(output, data + 12, 4) == 0x2000);
    assert(read_le(output, data + 20, 4) == 0x400);
    assert(read_le(output, bss + 8, 4) == 0x1234);
    assert(read_le(output, bss + 12, 4) == 0x3000);
    assert(read_le(output, bss + 16, 4) == 0);
    assert(read_le(output, bss + 20, 4) == 0);
    assert(read_le(output, 0x200, 3) == 0xc3c031);
    assert(read_le(output, 0x400, 4) == 0x04030201);
    for (size_t i = 0x203; i < 0x400; ++i)
        assert(output[i] == 0);
    for (size_t i = 0x404; i < output.size(); ++i)
        assert(output[i] == 0);

    std::vector<uint8_t> explicit_empty;
    const bool empty_ok = encode_amd64_pe(sample_sections(), 0x1001, explicit_empty, error, {});
    assert(empty_ok && explicit_empty == output);
}

std::vector<PeImageSection> relocation_sections()
{
    auto sections = sample_sections();
    sections[1].memory_size = 0x1010;
    sections[1].bytes.resize(0x1010, 0);
    sections[2].rva = 0x4000;
    return sections;
}

void test_relocations()
{
    const auto sections = relocation_sections();
    std::vector<uint8_t> output;
    std::string error;
    const bool ok = encode_amd64_pe(sections, 0x1000, output, error,
                                    {0x3008, 0x2018, 0x2000});
    assert(ok && error.empty());
    const size_t coff = 0x84;
    const size_t opt = coff + 20;
    const size_t table = opt + 240;
    const size_t reloc_header = table + 3 * 40;
    const size_t directory = opt + 112 + 5 * 8;
    assert(read_le(output, coff + 2, 2) == 4);
    assert(read_le(output, coff + 18, 2) == 0x22);
    assert(read_le(output, opt + 70, 2) == 0x160);
    assert(read_le(output, opt + 24, 8) == 0x140000000ULL);
    assert(read_le(output, opt + 56, 4) == 0x7000);
    assert(read_le(output, directory, 4) == 0x6000);
    assert(read_le(output, directory + 4, 4) == 24);
    for (size_t i = 0; i < 16; ++i)
    {
        if (i != 5)
            assert(read_le(output, opt + 112 + i * 8, 8) == 0);
    }
    assert(read_le(output, reloc_header, 4) == 0x6c65722e);
    assert(read_le(output, reloc_header + 4, 2) == 0x636f);
    assert(read_le(output, reloc_header + 8, 4) == 24);
    assert(read_le(output, reloc_header + 12, 4) == 0x6000);
    assert(read_le(output, reloc_header + 16, 4) == 0x200);
    assert(read_le(output, reloc_header + 36, 4) == 0x42000040u);
    const size_t raw = static_cast<size_t>(read_le(output, reloc_header + 20, 4));
    assert(read_le(output, raw, 4) == 0x2000);
    assert(read_le(output, raw + 4, 4) == 12);
    assert(read_le(output, raw + 8, 2) == 0xa000);
    assert(read_le(output, raw + 10, 2) == 0xa018);
    assert(read_le(output, raw + 12, 4) == 0x3000);
    assert(read_le(output, raw + 16, 4) == 12);
    assert(read_le(output, raw + 20, 2) == 0xa008);
    assert(read_le(output, raw + 22, 2) == 0);
    assert(read_le(output, raw + 24, 8) == 0);

    std::vector<uint8_t> sorted_output;
    const bool sorted_ok = encode_amd64_pe(sections, 0x1000, sorted_output, error,
                                           {0x2000, 0x2018, 0x3008});
    assert(sorted_ok && sorted_output == output);
}

void test_cross_page_slot()
{
    auto sections = relocation_sections();
    std::vector<uint8_t> output;
    std::string error;
    const bool ok = encode_amd64_pe(sections, 0x1000, output, error, {0x2ffc});
    assert(ok && error.empty());
    const size_t opt = 0x98;
    const size_t reloc_header = opt + 240 + 3 * 40;
    const size_t raw = static_cast<size_t>(read_le(output, reloc_header + 20, 4));
    assert(read_le(output, opt + 112 + 5 * 8 + 4, 4) == 12);
    assert(read_le(output, raw, 4) == 0x2000);
    assert(read_le(output, raw + 4, 4) == 12);
    assert(read_le(output, raw + 8, 2) == 0xaffc);
    assert(read_le(output, raw + 10, 2) == 0);
}

void expect_failure(const std::vector<PeImageSection>& sections, uint32_t entry,
                    const std::vector<uint32_t>& locations = {},
                    const PeImportDirectories* imports = nullptr)
{
    std::vector<uint8_t> output = {0x12, 0x34};
    const std::vector<uint8_t> original = output;
    std::string error;
    const bool ok = encode_amd64_pe(sections, entry, output, error, locations, imports);
    assert(!ok && !error.empty());
    assert(output == original);
}

void test_rejections()
{
    expect_failure({}, 0x1000);
    expect_failure(sample_sections(), 0x1003);
    expect_failure(sample_sections(), 0x2000);
    expect_failure(sample_sections(), 0x3000);
    auto sections = sample_sections();
    sections[0].characteristics |= 0x80000000u;
    expect_failure(sections, 0x1000);
    sections = sample_sections();
    sections[1].rva = 0x1000;
    expect_failure(sections, 0x1000);
    sections = sample_sections();
    sections[0].memory_size = 2;
    expect_failure(sections, 0x1000);
    sections = sample_sections();
    sections[2].bytes.push_back(0);
    expect_failure(sections, 0x1000);
    sections = sample_sections();
    sections[2].rva = 0xfffff000u;
    sections[2].memory_size = 0x1000;
    expect_failure(sections, 0x1000);
    sections = sample_sections();
    sections[1].name = "too-long-name";
    expect_failure(sections, 0x1000);
}

void test_relocation_rejections()
{
    auto sections = relocation_sections();
    expect_failure(sections, 0x1000, {0x2000, 0x2000});
    expect_failure(sections, 0x1000, {0x2007, 0x2000});
    expect_failure(sections, 0x1000, {0});
    expect_failure(sections, 0x1000, {0x1000});
    expect_failure(sections, 0x1000, {0x3009});
    expect_failure(sections, 0x1000, {0x4000});
    expect_failure(sections, 0x1000, {0xffffffffu});
    sections[1].memory_size += 16;
    expect_failure(sections, 0x1000, {0x3010});
    sections = relocation_sections();
    sections[1].name = ".reloc";
    expect_failure(sections, 0x1000, {0x2000});
    sections = relocation_sections();
    sections.back().rva = 0xffffe000u;
    sections.back().memory_size = 0x1000;
    expect_failure(sections, 0x1000, {0x2000});
}

std::vector<PeImageSection> import_sections()
{
    auto sections = sample_sections();
    sections[1].name = ".idata";
    sections[1].memory_size = 0x100;
    sections[1].bytes.resize(0x80, 0);
    return sections;
}

void test_import_directories()
{
    const auto sections = import_sections();
    const PeImportDirectories imports{0x2000, 40, 0x2040, 16};
    std::vector<uint8_t> output;
    std::string error = "old error";
    const bool ok = encode_amd64_pe(sections, 0x1000, output, error, {}, &imports);
    assert(ok && error.empty());
    const size_t opt = 0x98;
    const size_t directories = opt + 112;
    assert(read_le(output, directories + 8, 4) == 0x2000);
    assert(read_le(output, directories + 12, 4) == 40);
    assert(read_le(output, directories + 12 * 8, 4) == 0x2040);
    assert(read_le(output, directories + 12 * 8 + 4, 4) == 16);
    for (size_t i = 0; i < 16; ++i)
        if (i != 1 && i != 12)
            assert(read_le(output, directories + i * 8, 8) == 0);
    const size_t idata_header = opt + 240 + 40;
    const size_t raw = static_cast<size_t>(read_le(output, idata_header + 20, 4));
    for (size_t i = 0; i < sections[1].bytes.size(); ++i)
        assert(output[raw + i] == sections[1].bytes[i]);

    // Both directory pairs coexist with the existing generated relocation section.
    std::vector<uint8_t> relocated;
    const bool relocated_ok = encode_amd64_pe(sections, 0x1000, relocated, error, {0x2060}, &imports);
    assert(relocated_ok && error.empty());
    assert(read_le(relocated, 0x86, 2) == 4);
    assert(read_le(relocated, 0x96, 2) == 0x22);
    assert(read_le(relocated, opt + 70, 2) == 0x160);
    assert(read_le(relocated, directories + 8, 4) == 0x2000);
    assert(read_le(relocated, directories + 12, 4) == 40);
    assert(read_le(relocated, directories + 12 * 8, 4) == 0x2040);
    assert(read_le(relocated, directories + 12 * 8 + 4, 4) == 16);
    assert(read_le(relocated, directories + 5 * 8, 4) == 0x5000);
    assert(read_le(relocated, directories + 5 * 8 + 4, 4) == 12);
    const size_t reloc_header = opt + 240 + 3 * 40;
    const size_t reloc_raw = static_cast<size_t>(read_le(relocated, reloc_header + 20, 4));
    assert(read_le(relocated, reloc_raw, 4) == 0x2000);
    assert(read_le(relocated, reloc_raw + 8, 2) == 0xa060);

    std::vector<uint8_t> no_imports;
    const bool absent_ok = encode_amd64_pe(sections, 0x1000, no_imports, error, {0x2060});
    assert(absent_ok && error.empty());
    assert(read_le(no_imports, directories + 8, 8) == 0);
    assert(read_le(no_imports, directories + 12 * 8, 8) == 0);
    assert(read_le(no_imports, directories + 5 * 8, 8) == read_le(relocated, directories + 5 * 8, 8));
}

void test_import_rejections()
{
    const auto sections = import_sections();
    const PeImportDirectories invalid[] = {
        {},
        {0, 40, 0x2040, 16},
        {0x2000, 0, 0x2040, 16},
        {0x2000, 40, 0, 16},
        {0x2000, 40, 0x2040, 0},
        {0x2001, 40, 0x2040, 16},
        {0x2000, 39, 0x2040, 16},
        {0x2000, 40, 0x2044, 16},
        {0x2000, 40, 0x2040, 12},
        {0x2000, 40, 0x2018, 16},
        {0x2020, 40, 0x2000, 40},
        {0x2000, 40, 0x2000, 16},
        {0x1000, 20, 0x2040, 16},
        {0x2000, 40, 0x3000, 8},
        {0x2060, 40, 0x2040, 16},
        {0x2000, 40, 0x2078, 16},
        {0x2000, 40, 0x2080, 8},
        {0xfffffff0u, 40, 0x2040, 16},
        {0x2000, 40, 0xfffffff8u, 16}
    };
    for (const auto& imports : invalid)
        expect_failure(sections, 0x1000, {0x2060}, &imports);

    const PeImportDirectories valid{0x2000, 40, 0x2040, 16};
    auto changed = sections;
    changed[1].name = ".data";
    expect_failure(changed, 0x1000, {}, &valid);
    changed = sections;
    changed[1].characteristics = 0x40000040u;
    expect_failure(changed, 0x1000, {}, &valid);
    changed = sections;
    changed[1].characteristics = 0xc0000080u;
    changed[1].bytes.clear();
    expect_failure(changed, 0x1000, {}, &valid);
    changed = sections;
    changed[1].bytes.resize(0x48);
    expect_failure(changed, 0x1000, {}, &valid);
    // A valid import range does not bypass relocation validation.
    expect_failure(sections, 0x1000, {0x207c}, &valid);
}

void test_import_adjacent_ranges()
{
    const auto sections = import_sections();
    const PeImportDirectories imports{0x2000, 40, 0x2028, 8};
    std::vector<uint8_t> output;
    std::string error;
    const bool ok = encode_amd64_pe(sections, 0x1000, output, error, {}, &imports);
    assert(ok && error.empty());
    assert(read_le(output, 0x98 + 112 + 8, 4) == 0x2000);
    assert(read_le(output, 0x98 + 112 + 12 * 8, 4) == 0x2028);
}

void write_u32(std::vector<uint8_t>& bytes, size_t offset, uint32_t value)
{
    assert(offset <= bytes.size() && 4 <= bytes.size() - offset);
    for (unsigned i = 0; i < 4; ++i)
        bytes[offset + i] = static_cast<uint8_t>(value >> (8 * i));
}

std::vector<PeImageSection> exception_sections()
{
    std::vector<PeImageSection> sections = {
        {".text", 0x1000, 0x20, 0x60000020u, std::vector<uint8_t>(0x20, 0xc3)},
        {".xdata", 0x2000, 8, 0x40000040u, {1, 0, 0, 0, 1, 0, 0, 0}},
        {".pdata", 0x3000, 24, 0x40000040u, std::vector<uint8_t>(24, 0)}
    };
    auto& rows = sections[2].bytes;
    write_u32(rows, 0, 0x1000);
    write_u32(rows, 4, 0x1010);
    write_u32(rows, 8, 0x2000);
    write_u32(rows, 12, 0x1010);
    write_u32(rows, 16, 0x1020);
    write_u32(rows, 20, 0x2004);
    return sections;
}

void test_exception_directory()
{
    const auto sections = exception_sections();
    std::vector<uint8_t> output;
    std::string error = "old error";
    const bool ok = encode_amd64_pe(sections, 0x1000, output, error);
    assert(ok && error.empty());
    const size_t opt = 0x98;
    const size_t directories = opt + 112;
    assert(read_le(output, directories + 3 * 8, 4) == 0x3000);
    assert(read_le(output, directories + 3 * 8 + 4, 4) == 24);
    for (size_t i = 0; i < 16; ++i)
        if (i != 3)
            assert(read_le(output, directories + i * 8, 8) == 0);
    const size_t header = opt + 240 + 2 * 40;
    const size_t raw = static_cast<size_t>(read_le(output, header + 20, 4));
    assert(read_le(output, header + 8, 4) == 24);
    assert(read_le(output, header + 12, 4) == 0x3000);
    assert(read_le(output, header + 36, 4) == 0x40000040u);
    assert(read_le(output, raw, 4) == 0x1000);
    assert(read_le(output, raw + 4, 4) == 0x1010);
    assert(read_le(output, raw + 8, 4) == 0x2000);
    assert(read_le(output, raw + 12, 4) == 0x1010);
    assert(read_le(output, raw + 16, 4) == 0x1020);
    assert(read_le(output, raw + 20, 4) == 0x2004);
    for (size_t i = 24; i < 0x200; ++i)
        assert(output[raw + i] == 0);

    // Exception and relocation directories coexist.
    std::vector<uint8_t> relocated;
    const bool relocated_ok = encode_amd64_pe(sections, 0x1000, relocated, error, {0x2000});
    assert(relocated_ok && error.empty());
    assert(read_le(relocated, directories + 3 * 8, 4) == 0x3000);
    assert(read_le(relocated, directories + 3 * 8 + 4, 4) == 24);
    assert(read_le(relocated, directories + 5 * 8, 4) == 0x4000);
    assert(read_le(relocated, directories + 5 * 8 + 4, 4) == 12);
}

void test_exception_rejections()
{
    auto sections = exception_sections();
    sections.push_back({".pdata", 0x4000, 12, 0x40000040u,
                        std::vector<uint8_t>(12, 0)});
    expect_failure(sections, 0x1000);

    sections = exception_sections();
    sections[2].bytes.clear();
    expect_failure(sections, 0x1000);
    sections = exception_sections();
    sections[2].bytes.resize(23);
    sections[2].memory_size = 23;
    expect_failure(sections, 0x1000);
    sections = exception_sections();
    sections[2].memory_size = 36;
    expect_failure(sections, 0x1000);
    sections = exception_sections();
    sections[2].characteristics = 0xc0000040u;
    expect_failure(sections, 0x1000);
    sections = exception_sections();
    sections[2].characteristics = 0x00000040u;
    expect_failure(sections, 0x1000);
    sections = exception_sections();
    sections[2].characteristics = 0x60000020u;
    expect_failure(sections, 0x1000);

    // Invalid bounds, overlap, duplicates, descending order and unmapped code.
    const struct { size_t offset; uint32_t value; } invalid_ranges[] = {
        {0, 0x1010}, {4, 0x0fff}, {4, 0x1021},
        {12, 0x100f}, {12, 0x1000}, {16, 0x1010},
        {0, 0x2000}, {16, 0xffffffffu}, {12, 0xfffffff0u}
    };
    for (const auto& change : invalid_ranges)
    {
        sections = exception_sections();
        write_u32(sections[2].bytes, change.offset, change.value);
        expect_failure(sections, 0x1000);
    }
    sections = exception_sections();
    auto& rows = sections[2].bytes;
    write_u32(rows, 0, 0x1010);
    write_u32(rows, 4, 0x1020);
    write_u32(rows, 12, 0x1000);
    write_u32(rows, 16, 0x1010);
    expect_failure(sections, 0x1000);

    // Unwind references must address aligned, initialized read-only data.
    const uint32_t invalid_unwind[] = {0, 0x2001, 0x2008, 0x1000, 0x3000u + 24, 0xfffffffcu};
    for (uint32_t unwind : invalid_unwind)
    {
        sections = exception_sections();
        write_u32(sections[2].bytes, 20, unwind);
        expect_failure(sections, 0x1000);
    }
    sections = exception_sections();
    sections[1].characteristics = 0xc0000040u;
    expect_failure(sections, 0x1000);
    sections = exception_sections();
    sections[1].memory_size = 12;
    sections[1].bytes.resize(6);
    expect_failure(sections, 0x1000);
    sections = exception_sections();
    sections[0].memory_size = 0x24;
    write_u32(sections[2].bytes, 16, 0x1024);
    expect_failure(sections, 0x1000);
    sections = exception_sections();
    sections[0].characteristics = 0x20000020u;
    expect_failure(sections, 0x1000);
}

} // namespace

int main()
{
    test_image();
    test_relocations();
    test_cross_page_slot();
    test_rejections();
    test_relocation_rejections();
    test_import_directories();
    test_import_rejections();
    test_import_adjacent_ranges();
    test_exception_directory();
    test_exception_rejections();
    return 0;
}

#include "native/image/pe_imports.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace {
using namespace native::image;

std::uint64_t read_le(const std::vector<std::uint8_t>& bytes, std::size_t offset, unsigned width)
{
    assert(offset <= bytes.size() && width <= bytes.size() - offset);
    std::uint64_t value = 0;
    for (unsigned i = 0; i < width; ++i) value |= static_cast<std::uint64_t>(bytes[offset + i]) << (8 * i);
    return value;
}
std::size_t offset_of(const PeImportTable& table, std::uint64_t rva)
{
    assert(rva >= table.section.rva);
    const auto offset = rva - table.section.rva;
    assert(offset < table.section.bytes.size());
    return static_cast<std::size_t>(offset);
}
std::string read_string(const std::vector<std::uint8_t>& bytes, std::size_t offset)
{
    std::string value;
    while (offset < bytes.size() && bytes[offset] != 0) value.push_back(static_cast<char>(bytes[offset++]));
    assert(offset < bytes.size());
    return value;
}
bool same_symbol(const PeImportSymbol& a, const PeImportSymbol& b)
{ return a.dll == b.dll && a.name == b.name && a.hint == b.hint && a.ordinal == b.ordinal; }

void test_mixed_imports()
{
    const std::vector<PeImportSymbol> symbols = {
        {"a.dll", "Named", 3}, {"A.DLL", "", 0, 42}, {"b.dll", "", 0, 65535}, {"a.dll", "Other", 9}
    };
    PeImportTable table{}; std::string error = "old";
    assert(build_pe_imports(0x3000, symbols, table, error) && error.empty());
    assert(table.slots.size() == symbols.size());
    const auto& bytes = table.section.bytes;
    const std::size_t descriptor_a = 0, descriptor_b = 20;
    const auto int_a = offset_of(table, read_le(bytes, descriptor_a, 4));
    const auto iat_a = offset_of(table, read_le(bytes, descriptor_a + 16, 4));
    const auto int_b = offset_of(table, read_le(bytes, descriptor_b, 4));
    const auto iat_b = offset_of(table, read_le(bytes, descriptor_b + 16, 4));
    const std::uint64_t flag = 0x8000000000000000ULL;
    const auto named = read_le(bytes, int_a, 8);
    assert(named == read_le(bytes, iat_a, 8));
    assert(read_le(bytes, offset_of(table, named), 2) == 3);
    assert(read_string(bytes, offset_of(table, named) + 2) == "Named");
    assert(read_le(bytes, int_a + 8, 8) == (flag | 42));
    assert(read_le(bytes, iat_a + 8, 8) == (flag | 42));
    assert(read_le(bytes, int_a + 16, 8) == read_le(bytes, iat_a + 16, 8));
    assert(read_le(bytes, int_b, 8) == (flag | 65535));
    assert(read_le(bytes, int_b + 8, 8) == 0 && read_le(bytes, iat_b + 8, 8) == 0);
    for (std::size_t i = 0; i < symbols.size(); ++i) assert(same_symbol(table.slots[i].symbol, symbols[i]));
}

void test_failures_are_unchanged()
{
    PeImportTable table{};
    table.section = {"sentinel", 123, 3, 42, {1, 2, 3}};
    table.directory_size = 77; table.iat_rva = 88; table.iat_size = 99;
    table.slots = {{{"old.dll", "Old", 9}, 1234}};
    const auto verify = [&]() {
        assert(table.section.name == "sentinel" && table.section.rva == 123);
        assert(table.section.bytes == std::vector<std::uint8_t>({1, 2, 3}));
        assert(table.directory_size == 77 && table.iat_rva == 88 && table.iat_size == 99);
        assert(table.slots.size() == 1 && table.slots[0].iat_rva == 1234);
    };
    std::string error;
    assert(!build_pe_imports(0x1000, {{"a.dll", "", 1, 4}}, table, error) && !error.empty()); verify();
    assert(!build_pe_imports(0x1000, {{"a.dll", "", 0, 4}, {"A.DLL", "", 0, 4}}, table, error)); verify();
    assert(!build_pe_imports(0x1000, {{"a.dll", "Foo", 0}, {"A.DLL", "Foo", 1}}, table, error)); verify();
    assert(!build_named_pe_imports(0x1000, {{"a.dll", "", 0, 4}}, table, error)); verify();
}
} // namespace

int main()
{
    test_mixed_imports();
    test_failures_are_unchanged();
    return 0;
}

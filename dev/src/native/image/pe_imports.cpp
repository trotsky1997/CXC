#include "native/image/pe_imports.h"

#include <algorithm>
#include <limits>
#include <map>
#include <new>
#include <set>
#include <stdexcept>
#include <utility>

namespace native {
namespace image {
namespace {

constexpr std::uint64_t max_section_size = 64ULL * 1024 * 1024;
constexpr std::size_t max_symbols = 65535;
constexpr std::size_t max_name_size = 65535;
constexpr std::uint64_t max_rva = (std::numeric_limits<std::uint32_t>::max)();
constexpr std::uint64_t ordinal_flag = 0x8000000000000000ULL;

struct DllGroup
{
    std::string name;
    std::vector<std::size_t> indices;
    std::set<std::string> named_exports;
    std::set<std::uint16_t> ordinal_exports;
    std::uint64_t int_offset = 0;
    std::uint64_t iat_offset = 0;
    std::uint64_t name_offset = 0;
};

std::string dll_key(std::string name)
{
    for (char& c : name)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return name;
}

bool valid_name(const std::string& name, bool dll)
{
    if (name.empty() || name.size() > max_name_size) return false;
    for (unsigned char c : name)
        if (c < 0x20 || c > 0x7e || (dll && (c == '/' || c == '\\' || c == ':'))) return false;
    return !dll || (name != "." && name != "..");
}

void put_le(std::vector<std::uint8_t>& bytes, std::uint64_t offset,
            std::uint64_t value, unsigned width)
{
    for (unsigned i = 0; i < width; ++i)
        bytes[static_cast<std::size_t>(offset + i)] = static_cast<std::uint8_t>(value >> (8 * i));
}

void put_string(std::vector<std::uint8_t>& bytes, std::uint64_t offset,
                const std::string& text)
{
    std::copy(text.begin(), text.end(), bytes.begin() + static_cast<std::size_t>(offset));
}

} // namespace

bool build_pe_imports(std::uint32_t section_rva,
                      const std::vector<PeImportSymbol>& symbols,
                      PeImportTable& out, std::string& error)
{
    auto fail = [&error](const char* message) { error = message; return false; };
    if (section_rva == 0 || (section_rva & 7u) != 0)
        return fail("Import section RVA must be nonzero and eight-byte aligned");
    if (symbols.empty() || symbols.size() > max_symbols)
        return fail("Import symbol count must be between 1 and 65535");

    try
    {
        std::vector<DllGroup> groups;
        std::map<std::string, std::size_t> group_indices;
        for (std::size_t i = 0; i < symbols.size(); ++i)
        {
            const auto& symbol = symbols[i];
            if (!valid_name(symbol.dll, true)) return fail("Invalid DLL name");
            const bool ordinal = symbol.ordinal.has_value();
            if (ordinal ? (!symbol.name.empty() || symbol.hint != 0)
                        : !valid_name(symbol.name, false))
                return fail("Invalid import identity");
            const std::string key = dll_key(symbol.dll);
            const auto inserted = group_indices.emplace(key, groups.size());
            if (inserted.second) { groups.emplace_back(); groups.back().name = symbol.dll; }
            auto& group = groups[inserted.first->second];
            const bool unique = ordinal
                ? group.ordinal_exports.insert(*symbol.ordinal).second
                : group.named_exports.insert(symbol.name).second;
            if (!unique) return fail("Duplicate import identity");
            group.indices.push_back(i);
        }

        const std::uint64_t directory_size = (static_cast<std::uint64_t>(groups.size()) + 1) * 20;
        std::uint64_t cursor = (directory_size + 7) & ~std::uint64_t(7);
        for (auto& group : groups)
        {
            group.int_offset = cursor;
            cursor += (static_cast<std::uint64_t>(group.indices.size()) + 1) * 8;
        }
        const std::uint64_t iat_offset = cursor;
        for (auto& group : groups)
        {
            group.iat_offset = cursor;
            cursor += (static_cast<std::uint64_t>(group.indices.size()) + 1) * 8;
        }
        const std::uint64_t iat_size = cursor - iat_offset;
        std::vector<std::uint64_t> hint_offsets(symbols.size(), 0);
        for (std::size_t i = 0; i < symbols.size(); ++i)
            if (!symbols[i].ordinal)
            {
                cursor = (cursor + 1) & ~std::uint64_t(1);
                hint_offsets[i] = cursor;
                cursor += 2 + static_cast<std::uint64_t>(symbols[i].name.size()) + 1;
            }
        for (auto& group : groups)
        {
            group.name_offset = cursor;
            cursor += static_cast<std::uint64_t>(group.name.size()) + 1;
        }
        if (cursor > max_section_size || cursor > max_rva - section_rva)
            return fail("Import section size or RVA overflow");

        PeImportTable result{};
        result.section.name = ".idata";
        result.section.rva = section_rva;
        result.section.memory_size = static_cast<std::uint32_t>(cursor);
        result.section.characteristics = 0xc0000040u;
        auto& bytes = result.section.bytes;
        bytes.resize(static_cast<std::size_t>(cursor), 0);
        result.directory_size = static_cast<std::uint32_t>(directory_size);
        result.iat_rva = static_cast<std::uint32_t>(section_rva + iat_offset);
        result.iat_size = static_cast<std::uint32_t>(iat_size);
        result.slots.resize(symbols.size());
        for (std::size_t g = 0; g < groups.size(); ++g)
        {
            const auto& group = groups[g];
            const std::uint64_t descriptor = static_cast<std::uint64_t>(g) * 20;
            put_le(bytes, descriptor, section_rva + group.int_offset, 4);
            put_le(bytes, descriptor + 12, section_rva + group.name_offset, 4);
            put_le(bytes, descriptor + 16, section_rva + group.iat_offset, 4);
            put_string(bytes, group.name_offset, group.name);
            for (std::size_t j = 0; j < group.indices.size(); ++j)
            {
                const std::size_t i = group.indices[j];
                const auto& symbol = symbols[i];
                const std::uint64_t step = static_cast<std::uint64_t>(j) * 8;
                std::uint64_t thunk = 0;
                if (symbol.ordinal)
                    thunk = ordinal_flag | *symbol.ordinal;
                else
                {
                    const std::uint64_t name_rva = section_rva + hint_offsets[i];
                    thunk = name_rva;
                    put_le(bytes, hint_offsets[i], symbol.hint, 2);
                    put_string(bytes, hint_offsets[i] + 2, symbol.name);
                }
                put_le(bytes, group.int_offset + step, thunk, 8);
                put_le(bytes, group.iat_offset + step, thunk, 8);
                result.slots[i] = {symbol, static_cast<std::uint32_t>(section_rva + group.iat_offset + step)};
            }
        }
        out = std::move(result);
        error.clear();
        return true;
    }
    catch (const std::bad_alloc&) { return fail("Insufficient memory for import table"); }
    catch (const std::length_error&) { return fail("Import table size overflow"); }
}

bool build_named_pe_imports(std::uint32_t section_rva,
                            const std::vector<PeImportSymbol>& symbols,
                            PeImportTable& out, std::string& error)
{
    for (const auto& symbol : symbols)
        if (symbol.ordinal)
        {
            error = "Named import builder does not accept ordinal imports";
            return false;
        }
    return build_pe_imports(section_rva, symbols, out, error);
}

} // namespace image
} // namespace native

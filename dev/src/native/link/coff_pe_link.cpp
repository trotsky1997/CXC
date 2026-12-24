#include "coff_pe_link.h"
#include "gpu_compile/coff_native_symbol_material.hpp"
#include "native/image/pe_executable.h"
#include "native/object/coff_object.h"

#include <algorithm>
#include <array>
#include <limits>
#include <map>
#include <utility>

namespace native::link {
namespace {
using namespace object;
using U32 = std::uint32_t;
using U64 = std::uint64_t;
constexpr U64 limit = 256ull * 1024 * 1024;
constexpr U64 absent = std::numeric_limits<U64>::max();

bool align_up(U64 value, U64 alignment, U64& result) {
    if (!alignment || (alignment & (alignment - 1)) || alignment > 4096 || value > limit)
        return false;
    result = (value + alignment - 1) & ~(alignment - 1);
    return result <= limit;
}

bool name_at(const ObjectFile& obj, U32 offset, std::string& name) {
    if (offset >= obj.strings.size()) return false;
    const auto first = obj.strings.begin() + offset;
    const auto last = std::find(first, obj.strings.end(), '\0');
    if (last == obj.strings.end()) return false;
    name.assign(first, last);
    return true;
}

bool add_signed(U64 base, std::int64_t addend, U64& result) {
    if (addend >= 0) {
        const U64 magnitude = static_cast<U64>(addend);
        if (magnitude > std::numeric_limits<U64>::max() - base) return false;
        result = base + magnitude;
    } else {
        const U64 magnitude = static_cast<U64>(-(addend + 1)) + 1;
        if (magnitude > base) return false;
        result = base - magnitude;
    }
    return true;
}

struct Definition {
    std::size_t object;
    U32 symbol;
};

// The loader searches the exception directory by the relocated start RVA.
// Contributions may arrive in a different order from their code sections.
void sort_runtime_functions(std::vector<std::uint8_t>& data) {
    using Row = std::array<std::uint8_t, 12>;
    std::vector<Row> entries(data.size() / 12);
    for (std::size_t i = 0; i < entries.size(); ++i)
        std::copy_n(data.begin() + i * 12, 12, entries[i].begin());
    const auto start = [](const Row& row) {
        return U32(row[0]) | U32(row[1]) << 8 | U32(row[2]) << 16 | U32(row[3]) << 24;
    };
    std::sort(entries.begin(), entries.end(), [&](const Row& a, const Row& b) {
        return start(a) < start(b);
    });
    for (std::size_t i = 0; i < entries.size(); ++i)
        std::copy(entries[i].begin(), entries[i].end(), data.begin() + i * 12);
}
}

CoffPeLinkResult link_coff_pe(const std::vector<object::ObjectFile>& objects,
                             std::string_view entry, RelocationDevice requested,
                             const std::vector<CoffPeImport>& imports) {
    CoffPeLinkResult result;
    auto fail = [&](const std::string& message) {
        result.image.clear();
        result.relocations = 0;
        result.error = "COFF PE: " + message;
        return result;
    };
    if (entry.empty()) return fail("empty entry name");
    if (objects.empty()) return fail("no input objects");

    std::map<std::string, std::size_t, std::less<>> declared;
    for (std::size_t i = 0; i < imports.size(); ++i) {
        const auto& name = imports[i].iat_symbol;
        if (name.empty() || name.find('\0') != std::string::npos)
            return fail("invalid IAT symbol");
        if (!declared.emplace(name, i).second) return fail("duplicate IAT symbol: " + name);
        const auto& function = imports[i].function_symbol;
        if (!function.empty()) {
            if (function.find('\0') != std::string::npos) return fail("invalid imported function symbol");
            if (!declared.emplace(function, i).second) return fail("duplicate imported function symbol: " + function);
        }
    }

    const auto symbols = resolve_coff_native_symbols(objects, requested);
    if (!symbols) return fail(symbols.error.empty() ? "symbol resolution failed" : symbols.error);
    result.used = symbols.resolution.linked.used;

    std::vector<std::vector<U64>> locations;
    std::map<std::string, Definition, std::less<>> definitions;
    std::map<std::string, std::size_t, std::less<>> unresolved_imports;
    for (std::size_t oi = 0; oi < objects.size(); ++oi) {
        const auto& obj = objects[oi];
        if (obj.architecture != target_model::Architecture::X86_64)
            return fail("unsupported architecture");
        if (obj.sections.empty() || obj.symbols.empty()) return fail("missing null entries");
        locations.emplace_back(obj.sections.size(), absent);
        for (std::size_t si = 1; si < obj.symbols.size(); ++si) {
            const auto& s = obj.symbols[si];
            std::string name;
            if (!name_at(obj, s.name, name) || name.empty()) return fail("invalid symbol name");
            if (s.type == SymbolType::Tls || s.binding == Binding::Weak)
                return fail("TLS and weak symbols unsupported");
            if (s.section == kCommonSection) return fail("common symbols unsupported");
            if (s.section != kUndefinedSection && s.section != kAbsoluteSection) {
                if (s.section >= obj.sections.size() || s.value > obj.sections[s.section].size)
                    return fail("symbol outside section: " + name);
            }
            if (s.binding != Binding::Global &&
                (s.binding != Binding::Local || s.section == kUndefinedSection))
                return fail("unsupported symbol binding: " + name);
        }
    }
    for (const auto& resolution : symbols.resolution.linked.resolutions) {
        if (resolution.name_id >= symbols.names.size()) return fail("invalid resolved symbol identity");
        const auto& name = symbols.names[resolution.name_id];
        if (resolution.state == SymbolState::conflict) return fail("ambiguous definition: " + name);
        if (resolution.state != SymbolState::strong && resolution.state != SymbolState::weak) {
            const auto it = declared.find(name);
            if (it == declared.end()) return fail("unresolved or unsupported symbol: " + name);
            unresolved_imports.emplace(name, it->second);
            continue;
        }
        if (resolution.selected >= symbols.resolution.origins.size())
            return fail("unavailable definition: " + name);
        const auto& origin = symbols.resolution.origins[resolution.selected];
        if (origin.object_id >= objects.size() || origin.symbol_id >= objects[origin.object_id].symbols.size())
            return fail("invalid selected definition: " + name);
        definitions.emplace(name, Definition{origin.object_id, origin.symbol_id});
    }
    const auto start = definitions.find(entry);
    if (start == definitions.end()) return fail("entry not found");

    const std::array<SectionKind, 5> kinds{{SectionKind::Text, SectionKind::Rodata,
                                           SectionKind::Data, SectionKind::Bss, SectionKind::Rodata}};
    const std::array<const char*, 5> names{{".text", ".rdata", ".data", ".bss", ".pdata"}};
    const std::array<U32, 5> flags{{0x60000020u, 0x40000040u, 0xc0000040u, 0xc0000080u, 0x40000040u}};
    std::vector<image::PeImageSection> output;
    U64 cursor = 0x1000;
    for (std::size_t ki = 0; ki < kinds.size(); ++ki) {
        U64 base;
        if (!align_up(cursor, 4096, base)) return fail("image too large");
        U64 end = base;
        image::PeImageSection segment{names[ki], static_cast<U32>(base), 0, flags[ki], {}};
        bool contributed = false;
        for (std::size_t oi = 0; oi < objects.size(); ++oi) {
            const auto& obj = objects[oi];
            for (std::size_t si = 1; si < obj.sections.size(); ++si) {
                if (symbols.discarded_sections[oi][si]) continue;
                const auto& s = obj.sections[si];
                if (ki == 0 && s.kind != SectionKind::Text && s.kind != SectionKind::Rodata &&
                    s.kind != SectionKind::Data && s.kind != SectionKind::Bss) {
                    if (s.kind != SectionKind::Metadata && s.kind != SectionKind::MetadataStrings &&
                        s.kind != SectionKind::Null) return fail("unsupported section kind");
                    if (!s.relocations.empty()) return fail("metadata relocations unsupported");
                }
                if (s.kind != kinds[ki]) continue;
                if (s.kind == SectionKind::Rodata) {
                    std::string name;
                    if (!name_at(obj, s.name, name)) return fail("invalid COFF section name");
                    const bool unwind = name == ".pdata" || name.compare(0, 7, ".pdata$") == 0;
                    if (unwind != (ki == 4)) continue;
                    if (unwind && s.size % 12 != 0) return fail("malformed runtime function contribution");
                }
                if ((s.kind == SectionKind::Bss && (!s.bytes.empty() || !s.relocations.empty())) ||
                    (s.kind != SectionKind::Bss && s.size != s.bytes.size()))
                    return fail("inconsistent section size");
                U64 slot;
                if (!align_up(end, ki == 4 ? 4 : s.align, slot) || s.size > limit - slot)
                    return fail("invalid section alignment or size");
                locations[oi][si] = slot;
                end = slot + s.size;
                contributed = true;
                if (ki != 3) {
                    segment.bytes.resize(static_cast<std::size_t>(end - base), 0);
                    std::copy(s.bytes.begin(), s.bytes.end(), segment.bytes.begin() + (slot - base));
                }
            }
        }
        if (contributed && end != base) {
            segment.memory_size = static_cast<U32>(end - base);
            output.push_back(std::move(segment));
            cursor = end;
        }
    }

    std::map<std::string, U32, std::less<>> import_addresses;
    image::PeImportDirectories directories{};
    const image::PeImportDirectories* directory_ptr = nullptr;
    if (!unresolved_imports.empty()) {
        std::vector<const CoffPeImport*> selected;
        std::vector<image::PeImportSymbol> material;
        std::size_t thunk_count = 0;
        for (const auto& item : imports) {
            const bool needs_code = unresolved_imports.find(item.function_symbol) != unresolved_imports.end();
            if (needs_code || unresolved_imports.find(item.iat_symbol) != unresolved_imports.end()) {
                selected.push_back(&item);
                material.push_back(item.symbol);
                if (needs_code) ++thunk_count;
            }
        }
        // A function and its __imp_ reference share one IAT slot. Only an
        // ordinary reference needs an executable AMD64 RIP-relative jump.
        constexpr U64 thunk_size = 6;
        U64 thunk_base, base;
        if (!align_up(cursor, 4096, thunk_base) || thunk_count > (limit - thunk_base) / thunk_size ||
            !align_up(thunk_base + thunk_count * thunk_size, 4096, base) || base == limit)
            return fail("image too large");
        image::PeImageSection thunks{".ithunk", static_cast<U32>(thunk_base),
                                    static_cast<U32>(thunk_count * thunk_size), flags.front(), {}};
        image::PeImportTable table{};
        std::string error;
        if (!image::build_pe_imports(static_cast<U32>(base), material, table, error))
            return fail(error.empty() ? "import table construction failed" : error);
        if (table.section.rva != base || table.section.memory_size > limit - base ||
            table.slots.size() != material.size()) return fail("invalid import table");
        // The builder returns slots in the same order as the input records.
        for (std::size_t i = 0; i < selected.size(); ++i) {
            const auto& item = *selected[i];
            const U32 rva = table.slots[i].iat_rva;
            if (rva < base || U64(rva) + 8 > base + table.section.memory_size)
                return fail("invalid import slot RVA");
            import_addresses.emplace(item.iat_symbol, rva);
            if (unresolved_imports.find(item.function_symbol) != unresolved_imports.end()) {
                const auto thunk = thunk_base + thunks.bytes.size();
                const auto displacement = static_cast<U32>(rva - (thunk + thunk_size));
                thunks.bytes.insert(thunks.bytes.end(), {0xff, 0x25});
                for (unsigned byte = 0; byte < 4; ++byte)
                    thunks.bytes.push_back(static_cast<std::uint8_t>(displacement >> (8 * byte)));
                import_addresses.emplace(item.function_symbol, static_cast<U32>(thunk));
            }
        }
        directories.descriptor_rva = static_cast<U32>(base);
        directories.descriptor_size = table.directory_size;
        directories.iat_rva = table.iat_rva;
        directories.iat_size = table.iat_size;
        directory_ptr = &directories;
        if (!thunks.bytes.empty()) output.push_back(std::move(thunks));
        output.push_back(std::move(table.section));
    }

    auto address = [&](std::size_t oi, U32 index, U64& value) -> bool {
        const auto& obj = objects[oi];
        if (!index || index >= obj.symbols.size()) return false;
        const auto* sym = &obj.symbols[index];
        const bool discarded = sym->section < obj.sections.size() && symbols.discarded_sections[oi][sym->section];
        if (sym->binding == Binding::Global && (sym->section == kUndefinedSection || discarded)) {
            std::string name;
            if (!name_at(obj, sym->name, name)) return false;
            const auto it = definitions.find(name);
            if (it == definitions.end()) {
                const auto imported = import_addresses.find(name);
                if (imported == import_addresses.end()) return false;
                value = imported->second;
                return true;
            }
            oi = it->second.object;
            sym = &objects[oi].symbols[it->second.symbol];
        }
        if (sym->section == kUndefinedSection || sym->section == kAbsoluteSection ||
            sym->section >= locations[oi].size() || locations[oi][sym->section] == absent)
            return false;
        value = locations[oi][sym->section] + sym->value;
        return true;
    };
    const auto& entry_obj = objects[start->second.object];
    const auto& entry_sym = entry_obj.symbols[start->second.symbol];
    U64 entry_rva;
    if (!address(start->second.object, start->second.symbol, entry_rva) ||
        entry_sym.section >= entry_obj.sections.size() ||
        entry_obj.sections[entry_sym.section].kind != SectionKind::Text ||
        entry_sym.value >= entry_obj.sections[entry_sym.section].size)
        return fail("entry is not inside executable code");

    std::vector<U32> dir64_locations;
    for (std::size_t oi = 0; oi < objects.size(); ++oi) {
        const auto& obj = objects[oi];
        for (std::size_t si = 1; si < obj.sections.size(); ++si) {
            if (symbols.discarded_sections[oi][si]) continue;
            const auto& section = obj.sections[si];
            if (section.relocations.empty()) continue;
            const U64 base = locations[oi][si];
            if (base == absent) return fail("relocation in unloaded section");
            auto out = std::find_if(output.begin(), output.end(), [&](const auto& seg) {
                return base >= seg.rva && base < U64(seg.rva) + seg.memory_size;
            });
            if (out == output.end()) return fail("relocation in empty section");
            std::vector<std::pair<U64, U64>> ranges;
            for (const auto& rel : section.relocations) {
                U64 width;
                if (rel.type == R_X86_64_PC32 || rel.type == R_COFF_AMD64_ADDR32NB) width = 4;
                else if (rel.type == R_X86_64_64) width = 8;
                else return fail("unsupported relocation type " + std::to_string(rel.type));
                if (rel.offset > section.size || section.size - rel.offset < width)
                    return fail("relocation outside section");
                ranges.emplace_back(rel.offset, rel.offset + width);
                U64 target;
                if (!address(oi, rel.symbol, target)) return fail("invalid relocation target");
                U64 value;
                if (rel.type == R_X86_64_PC32) {
                    const auto place = static_cast<std::int64_t>(base + rel.offset);
                    const auto delta = static_cast<std::int64_t>(target) - place;
                    // The reader already subtracts 4 plus the REL32 variant from addend.
                    if (rel.addend < std::numeric_limits<std::int32_t>::min() - delta ||
                        rel.addend > std::numeric_limits<std::int32_t>::max() - delta)
                        return fail("REL32 overflow");
                    value = static_cast<U32>(delta + rel.addend);
                } else if (rel.type == R_COFF_AMD64_ADDR32NB) {
                    if (!add_signed(target, rel.addend, value) || value > std::numeric_limits<U32>::max())
                        return fail("ADDR32NB overflow");
                } else {
                    if (!add_signed(image::amd64_pe_image_base + target, rel.addend, value))
                        return fail("ADDR64 overflow");
                    dir64_locations.push_back(static_cast<U32>(base + rel.offset));
                }
                const U64 pos = base - out->rva + rel.offset;
                if (pos > out->bytes.size() || out->bytes.size() - pos < width)
                    return fail("relocation outside image data");
                for (unsigned b = 0; b < width; ++b)
                    out->bytes[static_cast<std::size_t>(pos) + b] = static_cast<std::uint8_t>(value >> (8 * b));
                ++result.relocations;
            }
            std::sort(ranges.begin(), ranges.end());
            for (std::size_t i = 1; i < ranges.size(); ++i)
                if (ranges[i].first < ranges[i - 1].second) return fail("overlapping relocations");
        }
    }
    for (auto& section : output)
        if (section.name == ".pdata") sort_runtime_functions(section.bytes);
    std::string error;
    if (!image::encode_amd64_pe(output, static_cast<U32>(entry_rva), result.image, error,
                                dir64_locations, directory_ptr))
        return fail(error.empty() ? "PE encoding failed" : error);
    return result;
}
} // namespace native::link

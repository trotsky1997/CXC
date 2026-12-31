#include "coff_native_symbol_material.hpp"
#include "target_model.h"
#include <limits>
#include <unordered_map>
#include <utility>

namespace native { namespace link {

CoffNativeSymbolMaterialResult resolve_coff_native_symbols(
    const std::vector<native::object::ObjectFile>& input,
    RelocationDevice requested, NativeSymbolBatchLimits limits, bool select_groups)
{
    using namespace native::object;
    CoffNativeSymbolMaterialResult result;
    auto fail = [&](const std::string& error) {
        result.error = error;
        return std::move(result);
    };
    const auto max_id = (std::numeric_limits<std::uint32_t>::max)();
    if (input.size() > limits.objects || input.size() > max_id)
        return fail("COFF object count exceeds the native symbol batch limit");

    // Select groups in input order before constructing any symbol material.
    // A group signature refers to a symbol in its own object.
    std::unordered_map<std::string, std::size_t> group_owners;
    for (std::size_t oi = 0; oi < input.size(); ++oi) {
        const auto& obj = input[oi];
        const std::string context = "COFF object " + std::to_string(oi) +
            (obj.path.empty() ? "" : " (" + obj.path + ")");
        if (obj.architecture != target_model::Architecture::X86_64)
            return fail(context + ": only AMD64 objects are supported");
        if (obj.sections.empty() || obj.symbols.empty())
            return fail(context + ": missing null section or symbol entry");
        if (obj.sections.size() > max_id || obj.symbols.size() > max_id)
            return fail(context + ": section or symbol index exceeds the native ID range");
        result.discarded_sections.emplace_back(obj.sections.size(), false);
        if (!select_groups) continue;
        for (const auto& group : obj.groups) {
            if (group.signature == 0 || group.signature >= obj.symbols.size())
                return fail(context + ": invalid group signature symbol");
            const auto& signature = obj.symbols[group.signature];
            bool discard = false;
            if (signature.binding == Binding::Global) {
                if (signature.name >= obj.strings.size())
                    return fail(context + ": invalid group signature name offset");
                const auto begin = obj.strings.begin() + signature.name;
                auto end = begin;
                while (end != obj.strings.end() && *end != '\0') ++end;
                if (end == obj.strings.end() || begin == end)
                    return fail(context + ": missing or unterminated group signature name");
                auto inserted = group_owners.emplace(std::string(begin, end), oi);
                discard = !inserted.second && inserted.first->second != oi;
            }
            for (const auto section : group.sections) {
                if (section == 0 || section >= obj.sections.size())
                    return fail(context + ": invalid group section index");
                if (discard) result.discarded_sections[oi][section] = true;
            }
        }
    }

    result.names.emplace_back();
    std::unordered_map<std::string, std::uint32_t> name_ids;
    std::size_t section_count = 0;
    std::size_t symbol_count = 0;
    for (std::size_t oi = 0; oi < input.size(); ++oi) {
        const auto& obj = input[oi];
        const std::string context = "COFF object " + std::to_string(oi) +
            (obj.path.empty() ? "" : " (" + obj.path + ")");
        NativeObjectMaterial material;
        material.object_id = static_cast<std::uint32_t>(oi);
        for (std::size_t si = 1; si < obj.sections.size(); ++si) {
            if (result.discarded_sections[oi][si]) continue;
            if (section_count >= limits.sections)
                return fail(context + ": section count exceeds the native symbol batch limit");
            ++section_count;
            material.section_ids.push_back(static_cast<std::uint32_t>(si));
        }
        for (std::size_t si = 1; si < obj.symbols.size(); ++si) {
            const auto& sym = obj.symbols[si];
            if (sym.section < obj.sections.size() && result.discarded_sections[oi][sym.section])
                continue;
            if (sym.binding == Binding::Local || sym.type == SymbolType::Section ||
                sym.type == SymbolType::File)
                continue;
            const std::string where = context + ", symbol " + std::to_string(si);
            if (sym.binding == Binding::Weak)
                return fail(where + ": weak COFF symbols are unsupported");
            if (sym.binding != Binding::Global)
                return fail(where + ": unsupported symbol binding");
            if (sym.section == kCommonSection)
                return fail(where + ": common COFF symbols are unsupported");
            if (sym.name >= obj.strings.size())
                return fail(where + ": invalid name offset");
            const auto begin = obj.strings.begin() + sym.name;
            auto end = begin;
            while (end != obj.strings.end() && *end != '\0') ++end;
            if (end == obj.strings.end() || begin == end)
                return fail(where + ": missing or unterminated global name");
            if (symbol_count >= limits.symbols)
                return fail(where + ": symbol count exceeds the native symbol batch limit");
            ++symbol_count;
            NativeSymbolMaterial entry;
            entry.symbol_id = static_cast<std::uint32_t>(si);
            entry.size = sym.size;
            if (sym.section == kUndefinedSection) {
                entry.binding = SymbolBinding::undefined;
            } else if (sym.section == kAbsoluteSection) {
                entry.binding = SymbolBinding::strong;
                entry.location = NativeSymbolLocation::absolute;
            } else {
                if (sym.section >= obj.sections.size())
                    return fail(where + ": invalid defining section");
                entry.binding = SymbolBinding::strong;
                entry.location = NativeSymbolLocation::section;
                entry.section_id = sym.section;
            }
            std::string name(begin, end);
            auto found = name_ids.find(name);
            if (found == name_ids.end()) {
                if (result.names.size() > max_id)
                    return fail(where + ": name ID range exhausted");
                const auto id = static_cast<std::uint32_t>(result.names.size());
                result.names.push_back(name);
                found = name_ids.emplace(std::move(name), id).first;
            }
            entry.name_id = found->second;
            material.symbols.push_back(entry);
        }
        result.objects.push_back(std::move(material));
    }
    result.resolution = resolve_native_cross_object_symbols(result.objects, requested, limits);
    if (!result.resolution)
        result.error = "Native symbol resolution failed: " + result.resolution.error;
    return result;
}

} } // namespace native::link

#include "coff_link_candidate_report.hpp"
#include <ostream>
#include <stdexcept>

namespace native { namespace link {
namespace {

const char* binding_name(SymbolBinding binding)
{
    switch (binding) {
    case SymbolBinding::strong: return "strong";
    case SymbolBinding::weak: return "weak";
    case SymbolBinding::common: return "common";
    case SymbolBinding::undefined: return "undefined";
    }
    throw std::invalid_argument("Invalid COFF symbol binding");
}

void write_json_string(std::ostream& out, const std::string& value)
{
    static const char hex[] = "0123456789abcdef";
    out.put('"');
    for (unsigned char c : value) {
        if (c == '"' || c == '\\') {
            out.put('\\');
            out.put(static_cast<char>(c));
        } else if (c < 0x20) {
            out.write("\\u00", 4);
            out.put(hex[c >> 4]);
            out.put(hex[c & 15]);
        } else {
            out.put(static_cast<char>(c));
        }
    }
    out.put('"');
}

void write_id(std::ostream& out, std::uint32_t id)
{
    // Avoid dependence on the caller's stream formatting and locale.
    char digits[10];
    unsigned count = 0;
    do {
        digits[count++] = static_cast<char>('0' + id % 10);
        id /= 10;
    } while (id);
    while (count) out.put(digits[--count]);
}

} // namespace

void write_coff_link_candidates_json(
    std::ostream& out, const CoffNativeSymbolMaterialResult& material)
{
    if (material) write_coff_link_candidates_json(out, material.names, material.resolution);
}

void write_coff_link_candidates_json(std::ostream& out,
    const std::vector<std::string>& names, const NativeCrossObjectSymbols& resolved)
{
    if (!resolved) return;
    const auto& candidates=resolved.linked.candidates;
    const auto& origins=resolved.origins;
    if (candidates.size() != origins.size())
        throw std::invalid_argument("COFF candidate and origin counts differ");

    for (std::size_t i = 0; i < candidates.size(); ++i) {
        const auto& candidate = candidates[i];
        const auto& origin = origins[i];
        if (candidate.name_id == 0 || candidate.name_id >= names.size() ||
            candidate.object_id != origin.object_id ||
            candidate.symbol_id != origin.symbol_id)
            throw std::invalid_argument("Invalid COFF candidate identity");
        (void)binding_name(candidate.binding);
    }

    out.put('[');
    for (std::size_t i = 0; i < candidates.size(); ++i) {
        if (i) out.put(',');
        const auto& candidate = candidates[i];
        const auto& origin = origins[i];
        out << "{\"name\":";
        write_json_string(out, names[candidate.name_id]);
        out << ",\"object\":";
        write_id(out, origin.object_id);
        out << ",\"symbol\":";
        write_id(out, origin.symbol_id);
        out << ",\"section\":";
        write_id(out, origin.section_id);
        out << ",\"binding\":";
        write_json_string(out, binding_name(candidate.binding));
        out << ",\"weakReference\":";
        out << (candidate.weak_reference ? "true" : "false");
        out.put('}');
    }
    out.put(']');
}

} } // namespace native::link

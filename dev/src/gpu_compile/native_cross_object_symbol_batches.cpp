#include "native_cross_object_symbol_batches.hpp"
#include <unordered_set>
#include <utility>

namespace native { namespace link {

NativeCrossObjectSymbols resolve_native_cross_object_symbols(
    const std::vector<NativeObjectMaterial>& objects,
    RelocationDevice requested, NativeSymbolBatchLimits limits)
{
    NativeCrossObjectSymbols out;
    if (requested != RelocationDevice::cpu && requested != RelocationDevice::gpu &&
        requested != RelocationDevice::automatic) {
        out.error = "invalid symbol device";
        return out;
    }
    // Hard ceilings also bound the stage's per-name scans. Caller limits may
    // tighten these ceilings. Count all supplied material, including archives.
    if (limits.objects > 4096 || limits.sections > 65536 || limits.symbols > 65536) {
        out.error = "symbol batch limits exceed supported ceilings";
        return out;
    }
    if (objects.size() > limits.objects) {
        out.error = "object limit exceeded";
        return out;
    }
    std::size_t section_count = 0, symbol_count = 0;
    for (const auto& object : objects) {
        if (object.section_ids.size() > limits.sections - section_count ||
            object.symbols.size() > limits.symbols - symbol_count) {
            out.error = "material limit exceeded";
            return out;
        }
        section_count += object.section_ids.size();
        symbol_count += object.symbols.size();
    }

    std::unordered_set<std::uint32_t> object_ids;
    std::vector<ResolvedSymbolCandidate> candidates;
    std::vector<NativeSymbolOrigin> origins;
    candidates.reserve(symbol_count);
    origins.reserve(symbol_count);
    for (const auto& object : objects) {
        if (!object_ids.insert(object.object_id).second) {
            out.error = "duplicate object ID";
            return out;
        }
        if (!object.archive_member && object.extracted) {
            out.error = "extraction flag on non-archive object";
            return out;
        }
        std::unordered_set<std::uint32_t> sections;
        for (auto id : object.section_ids) {
            if (!sections.insert(id).second) {
                out.error = "duplicate section ID within object";
                return out;
            }
        }
        std::unordered_set<std::uint32_t> symbols;
        for (const auto& symbol : object.symbols) {
            if (!symbols.insert(symbol.symbol_id).second) {
                out.error = "duplicate symbol ID within object";
                return out;
            }
            switch (symbol.binding) {
            case SymbolBinding::strong:
            case SymbolBinding::weak:
                if (symbol.location != NativeSymbolLocation::section &&
                    symbol.location != NativeSymbolLocation::absolute) {
                    out.error = "definition requires section or absolute location";
                    return out;
                }
                break;
            case SymbolBinding::common:
                if (!symbol.alignment || (symbol.alignment & (symbol.alignment - 1))) {
                    out.error = "common alignment must be a nonzero power of two";
                    return out;
                }
                // Common storage is allocated by the caller after resolution.
                // fall through
            case SymbolBinding::undefined:
                if (symbol.location != NativeSymbolLocation::none) {
                    out.error = "common or undefined symbol has a location";
                    return out;
                }
                break;
            default:
                out.error = "invalid symbol binding";
                return out;
            }
            if (symbol.location == NativeSymbolLocation::section &&
                !sections.count(symbol.section_id)) {
                out.error = "symbol references an unknown section";
                return out;
            }
            if (object.archive_member && !object.extracted) continue;
            ResolvedSymbolCandidate candidate;
            candidate.name_id = symbol.name_id;
            candidate.object_id = object.object_id;
            candidate.symbol_id = symbol.symbol_id;
            candidate.binding = symbol.binding;
            candidate.weak_reference = symbol.weak_reference;
            candidate.size = symbol.size;
            candidate.alignment = symbol.alignment;
            candidates.push_back(candidate);
            NativeSymbolOrigin origin;
            origin.object_id = object.object_id;
            origin.symbol_id = symbol.symbol_id;
            origin.location = symbol.location;
            origin.section_id = symbol.section_id;
            origin.archive_member = object.archive_member;
            origin.member_id = object.member_id;
            origins.push_back(origin);
        }
    }
    // The native record adapter invokes link_symbols and preserves its device
    // selection, conflict states, weak zero semantics and common aggregation.
    auto linked = resolve_native_symbols(candidates, requested);
    if (!linked) {
        out.error = std::move(linked.error);
        return out;
    }
    out.linked = std::move(linked);
    out.origins = std::move(origins);
    return out;
}

} } // namespace native::link

#include "native_archive_resolution.hpp"

#include <algorithm>
#include <limits>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace native { namespace link {
namespace {

NativeArchivePlan failure(std::string message) {
    NativeArchivePlan plan;
    plan.error = std::move(message);
    return plan;
}

bool definition(SymbolBinding binding) {
    return binding == SymbolBinding::strong || binding == SymbolBinding::weak ||
           binding == SymbolBinding::common;
}

// Use the same resolver as the final link to determine the current demand.
// Candidate indices here are temporary and never escape the planner.
NativeSymbolResult current_symbols(const std::vector<NativeObjectMaterial>& objects,
                                   RelocationDevice requested) {
    std::vector<ResolvedSymbolCandidate> candidates;
    for (const auto& object : objects) {
        for (const auto& symbol : object.symbols) {
            candidates.push_back({symbol.name_id, object.object_id, symbol.symbol_id,
                                  symbol.binding, symbol.weak_reference,
                                  symbol.size, symbol.alignment});
        }
    }
    return resolve_native_symbols(candidates, requested);
}

using Demand = std::unordered_map<std::uint32_t, SymbolState>;

bool refresh_demand(const std::vector<NativeObjectMaterial>& objects,
                    RelocationDevice requested, Demand& demand, std::string& error) {
    auto result = current_symbols(objects, requested);
    if (!result) {
        error = result.error;
        return false;
    }
    demand.clear();
    for (const auto& resolution : result.resolutions) {
        if (resolution.state == SymbolState::unresolved_strong ||
            resolution.state == SymbolState::common) {
            demand.emplace(resolution.name_id, resolution.state);
        }
    }
    return true;
}

bool eligible(const NativeObjectMaterial& object, const Demand& demand,
              std::uint32_t& name, bool& replaces_common) {
    // The first eligible symbol in reader order supplies the extraction reason.
    for (const auto& symbol : object.symbols) {
        if (!definition(symbol.binding)) continue;
        const auto found = demand.find(symbol.name_id);
        if (found == demand.end()) continue;
        if (found->second == SymbolState::common &&
            symbol.binding != SymbolBinding::strong) continue;
        name = symbol.name_id;
        replaces_common = found->second == SymbolState::common;
        return true;
    }
    return false;
}

bool add_within(std::size_t& total, std::size_t amount, std::size_t limit) {
    if (total > limit || amount > limit - total) return false;
    total += amount;
    return true;
}

} // namespace

NativeArchivePlan plan_native_archive_resolution(const NativeArchiveInputs& inputs,
                                                 RelocationDevice requested,
                                                 NativeSymbolBatchLimits limits) {
    if (inputs.objects.size() > limits.objects) return failure("object limit exceeded");
    std::size_t sections = 0, symbols = 0;
    std::unordered_set<std::uint32_t> object_ids;
    for (const auto& object : inputs.objects) {
        if (!object_ids.insert(object.object_id).second)
            return failure("duplicate object ID");
        if (!add_within(sections, object.section_ids.size(), limits.sections) ||
            !add_within(symbols, object.symbols.size(), limits.symbols))
            return failure("section or symbol limit exceeded");
        std::unordered_set<std::uint32_t> symbol_ids;
        for (const auto& symbol : object.symbols) {
            if (!symbol_ids.insert(symbol.symbol_id).second)
                return failure("duplicate symbol ID in object");
            switch (symbol.binding) {
            case SymbolBinding::strong:
            case SymbolBinding::weak:
            case SymbolBinding::common:
            case SymbolBinding::undefined: break;
            default: return failure("unsupported symbol binding");
            }
            if (symbol.binding == SymbolBinding::common &&
                (symbol.alignment == 0 || (symbol.alignment & (symbol.alignment - 1)) != 0))
                return failure("invalid common alignment");
        }
    }

    const auto absent = std::numeric_limits<std::size_t>::max();
    std::vector<std::size_t> owner(inputs.objects.size(), absent);
    for (std::size_t a = 0; a < inputs.archives.size(); ++a) {
        std::unordered_set<std::uint32_t> member_ids;
        for (const auto index : inputs.archives[a].members) {
            if (index >= inputs.objects.size()) return failure("archive member index out of range");
            if (owner[index] != absent) return failure("object occurs in multiple archive positions");
            owner[index] = a;
            if (!member_ids.insert(inputs.objects[index].member_id).second)
                return failure("duplicate member ID in archive");
        }
    }

    // Validate the entire command structure before deciding any extraction.
    std::vector<bool> direct_seen(inputs.objects.size(), false);
    for (const auto& group : inputs.groups) {
        if (group.kind != NativeLinkGroupKind::sequence && group.kind != NativeLinkGroupKind::rescan)
            return failure("unsupported link group");
        for (const auto& input : group.inputs) {
            switch (input.kind) {
            case NativeLinkInputKind::object:
                if (input.index >= inputs.objects.size()) return failure("object index out of range");
                if (owner[input.index] != absent) return failure("archive member used as direct object");
                if (direct_seen[input.index]) return failure("duplicate direct object");
                direct_seen[input.index] = true;
                break;
            case NativeLinkInputKind::archive:
                if (input.index >= inputs.archives.size()) return failure("archive index out of range");
                break;
            default: return failure("unsupported link input");
            }
        }
    }

    NativeArchivePlan plan;
    std::vector<bool> included(inputs.objects.size(), false);
    Demand demand;
    std::string error;
    auto include = [&](std::size_t index, bool archive) {
        auto object = inputs.objects[index];
        object.archive_member = archive;
        object.extracted = archive;
        if (!archive) object.member_id = 0;
        plan.objects.push_back(std::move(object));
        included[index] = true;
        return refresh_demand(plan.objects, requested, demand, error);
    };

    // Establish demand even for an empty command. Explicit device failures
    // must propagate rather than silently changing the requested device.
    if (!refresh_demand(plan.objects, requested, demand, error)) return failure(error);

    auto scan_archive = [&](std::size_t archive_index, bool& changed) {
        const auto& members = inputs.archives[archive_index].members;
        bool added;
        do {
            added = false;
            for (std::size_t position = 0; position < members.size(); ++position) {
                const auto index = members[position];
                if (included[index]) continue;
                std::uint32_t name = 0;
                bool common = false;
                if (!eligible(inputs.objects[index], demand, name, common)) continue;
                plan.extractions.push_back({archive_index, position, index,
                    inputs.objects[index].member_id, name, common});
                if (!include(index, true)) return false;
                added = changed = true;
            }
        } while (added);
        return true;
    };

    for (const auto& group : inputs.groups) {
        bool changed;
        bool first = true;
        do {
            changed = false;
            for (const auto& input : group.inputs) {
                if (input.kind == NativeLinkInputKind::object) {
                    if (first) {
                        if (!include(input.index, false)) return failure(error);
                        changed = true;
                    }
                } else if (!scan_archive(input.index, changed)) {
                    return failure(error);
                }
            }
            first = false;
        } while (group.kind == NativeLinkGroupKind::rescan && changed);
    }

    plan.symbols = resolve_native_cross_object_symbols(plan.objects, requested, limits);
    if (!plan.symbols) return failure(plan.symbols.error);
    return plan;
}

} } // namespace native::link

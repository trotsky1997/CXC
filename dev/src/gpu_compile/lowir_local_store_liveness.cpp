#include "gpu_compile/lowir_local_store_liveness.hpp"

#include <unordered_map>
#include <unordered_set>

namespace cxc { namespace gpu_compile {
namespace {

bool direct_local_access(const LowirMemoryAccessRangeInput& a,
                         const LowirPointerOrigins& origins) {
    if (!a.known_slot_base || a.slot_id == lowir::kNoId ||
        a.address_temp == lowir::kNoId || !a.offset_known ||
        !a.width_known || a.access_width_bytes == 0 || !a.slot_size_known ||
        a.byte_offset < 0)
        return false;
    const auto offset = static_cast<std::uint64_t>(a.byte_offset);
    if (offset > a.slot_size_bytes ||
        a.access_width_bytes > a.slot_size_bytes - offset)
        return false;

    // Require a single unambiguous origin for the address temporary.
    const LowirPointerOriginRow* row = nullptr;
    for (const auto& candidate : origins.rows) {
        if (candidate.temp != a.address_temp) continue;
        if (row) return false;
        row = &candidate;
    }
    return row && !row->unknown && row->origins.size() == 1 &&
        row->origins[0].kind == PointerOriginKind::slot &&
        row->origins[0].id == a.slot_id;
}

bool same_complete_access(const LowirMemoryAccessRangeInput& a,
                          const LowirMemoryAccessRangeInput& b) {
    return a.address_temp == b.address_temp && a.slot_id == b.slot_id &&
        a.byte_offset == b.byte_offset &&
        a.access_width_bytes == b.access_width_bytes;
}

} // namespace

LocalStoreLiveness observe_local_store_liveness(
    const LowirPointerOrigins& origins, const LocalInstructionFacts& facts,
    const std::vector<LocalStoreBlockOrder>& blocks) {
    LocalStoreLiveness result;
    using Access = LowirMemoryAccessRangeInput;
    std::unordered_map<lowir::InstId, const Access*> accesses;
    std::unordered_set<lowir::InstId> barriers;
    for (const auto& a : facts.accesses) {
        if (!accesses.emplace(a.instruction, &a).second)
            barriers.insert(a.instruction);
    }
    for (const auto& c : facts.calls) barriers.insert(c.instruction);
    for (const auto& e : facts.return_escapes) barriers.insert(e.instruction);
    for (const auto& e : facts.exception_sites) barriers.insert(e.instruction);

    // Duplicate instruction placement makes execution order ambiguous.
    std::unordered_set<lowir::InstId> placed;
    for (const auto& block : blocks) {
        for (auto id : block.instructions) {
            if (id == lowir::kNoId || !placed.insert(id).second)
                barriers.insert(id);
        }
    }

    for (const auto& block : blocks) {
        const Access* pending = nullptr;
        std::size_t pending_index = 0;
        for (auto id : block.instructions) {
            const auto it = accesses.find(id);
            if (barriers.count(id) || it == accesses.end()) {
                result.unsupported.push_back(id);
                pending = nullptr;
                continue;
            }
            const auto& a = *it->second;
            if (a.access == PointerAccessKind::load) {
                // Even an unresolved load can observe the pending store.
                if (!direct_local_access(a, origins)) result.unsupported.push_back(id);
                pending = nullptr;
                continue;
            }
            if (a.access != PointerAccessKind::store) {
                result.unsupported.push_back(id);
                pending = nullptr;
                continue;
            }
            result.stores.push_back({id, lowir::kNoId});
            if (!direct_local_access(a, origins)) {
                result.unsupported.push_back(id);
                pending = nullptr;
                continue;
            }
            if (pending && same_complete_access(*pending, a))
                result.stores[pending_index].overwritten_by = id;
            // Any intervening store ends the previous candidate's lifetime.
            pending = &a;
            pending_index = result.stores.size() - 1;
        }
    }
    return result;
}

LocalStoreLiveness observe_local_store_liveness(
    const lowir::Program& program, const lowir::FunctionBody& body,
    const LowirPointerOrigins& origins,
    const std::vector<LocalStoreBlockOrder>& blocks) {
    return observe_local_store_liveness(
        origins, collect_local_instruction_facts(program, body, origins), blocks);
}

} } // namespace cxc::gpu_compile

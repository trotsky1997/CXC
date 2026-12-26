#include "gpu_compile/lowir_live_borrow_uses.hpp"
#include "gpu_compile/live_alias_batch.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <tuple>
#include <utility>

namespace cxc { namespace gpu_compile {
namespace {

using TempSet = std::set<lowir::TempId>;
using SlotSet = std::set<lowir::SlotId>;

struct SlotOrigins {
    SlotSet slots;
    bool unknown = true;
};

LowirLiveBorrowUses failure(LiveBorrowStatus status) {
    LowirLiveBorrowUses result;
    result.status = status;
    return result;
}

bool valid_temp(lowir::TempId id, std::size_t count) {
    return id != lowir::kNoId && static_cast<std::size_t>(id) < count;
}

// A missing or incomplete origin row can denote any local slot. A known
// global or null origin contributes no local slot to the may-origin set.
bool collect_origins(const LowirPointerOrigins& origins,
                     std::size_t temp_count, std::size_t slot_count,
                     std::vector<SlotOrigins>& result) {
    result.resize(temp_count);
    TempSet seen;
    for (const auto& row : origins.rows) {
        if (!valid_temp(row.temp, temp_count) || !seen.insert(row.temp).second)
            return false;
        auto& entry = result[row.temp];
        entry.unknown = row.unknown || row.origins.empty();
        for (const auto& origin : row.origins) {
            switch (origin.kind) {
            case PointerOriginKind::slot:
                if (origin.id == lowir::kNoId ||
                    static_cast<std::size_t>(origin.id) >= slot_count)
                    return false;
                entry.slots.insert(static_cast<lowir::SlotId>(origin.id));
                break;
            case PointerOriginKind::global:
                if (origin.id == lowir::kNoId) entry.unknown = true;
                break;
            case PointerOriginKind::nullable:
                break;
            default:
                entry.unknown = true;
                break;
            }
        }
    }
    return true;
}

struct WrittenSlot {
    lowir::SlotId slot;
    LiveAliasReason reason;
};

void add_all_slots(std::vector<WrittenSlot>& writes, std::size_t count,
                   LiveAliasReason reason) {
    for (std::size_t i = 0; i < count; ++i)
        writes.push_back({static_cast<lowir::SlotId>(i), reason});
}

bool collect_writes(const LiveBorrowInstruction& inst,
                    const std::map<lowir::InstId, LocalCallEffect>& calls,
                    const std::vector<SlotOrigins>& origins,
                    std::size_t slot_count, std::vector<WrittenSlot>& writes) {
    if (inst.call) {
        auto it = calls.find(inst.instruction);
        if (it == calls.end() || !it->second.boundary_known) {
            add_all_slots(writes, slot_count, LiveAliasReason::unknown_call);
        } else if (it->second.may_write) {
            add_all_slots(writes, slot_count, LiveAliasReason::call_write);
        }
    }
    for (const auto& target : inst.writes) {
        switch (target.kind) {
        case LiveWriteKind::none:
            break;
        case LiveWriteKind::slot:
            if (target.slot == lowir::kNoId ||
                static_cast<std::size_t>(target.slot) >= slot_count)
                return false;
            writes.push_back({target.slot, LiveAliasReason::local_write});
            break;
        case LiveWriteKind::pointer:
            if (!valid_temp(target.pointer, origins.size())) return false;
            if (origins[target.pointer].unknown) {
                add_all_slots(writes, slot_count, LiveAliasReason::uncertain_write);
            } else {
                for (auto slot : origins[target.pointer].slots)
                    writes.push_back({slot, LiveAliasReason::local_write});
            }
            break;
        case LiveWriteKind::unknown:
        default:
            add_all_slots(writes, slot_count, LiveAliasReason::uncertain_write);
            break;
        }
    }
    return true;
}

bool row_less(const LowirLiveBorrowUse& a, const LowirLiveBorrowUse& b) {
    return std::tie(a.instruction, a.temporary, a.slot, a.reason) <
           std::tie(b.instruction, b.temporary, b.slot, b.reason);
}

// Only actual advisory row order. Comparator-equivalent rows have the
// same complete scalar fields. Preserve the existing reason merge below.
// root<end/2 bounds child arithmetic and accesses; no scratch allocation.
void sift_rows(std::vector<LowirLiveBorrowUse>& rows, std::size_t root,
               std::size_t end) {
    while (root < end / 2) {
        std::size_t child = root * 2 + 1;
        if (child + 1 < end && row_less(rows[child], rows[child + 1])) ++child;
        if (!row_less(rows[root], rows[child])) break;
        const LowirLiveBorrowUse saved = rows[root];
        rows[root] = rows[child]; rows[child] = saved;
        root = child;
    }
}
void order_rows(std::vector<LowirLiveBorrowUse>& rows) {
    const std::size_t n = rows.size();
    for (std::size_t root = n / 2; root != 0;)
        sift_rows(rows, --root, n);
    for (std::size_t end = n; end > 1;) {
        --end;
        const LowirLiveBorrowUse saved = rows[0];
        rows[0] = rows[end]; rows[end] = saved;
        sift_rows(rows, 0, end);
    }
}

} // namespace

LowirLiveBorrowUses analyze_lowir_live_borrow_uses(
    const lowir::FunctionBody& body, const LowirLiveness& liveness,
    const LowirPointerOrigins& origins, const LocalInstructionFacts& facts,
    const std::vector<LiveBorrowBlock>& blocks, Device requested) {
    const auto bad = [] { return failure(LiveBorrowStatus::invalid_input); };
    if (blocks.size() != body.layout.size() ||
        liveness.block_ids.size() != blocks.size() ||
        liveness.live_in.size() != blocks.size() ||
        liveness.live_out.size() != blocks.size()) return bad();

    std::vector<SlotOrigins> temp_origins;
    if (!collect_origins(origins, body.temps.size(), body.slots.size(), temp_origins))
        return bad();

    std::map<lowir::InstId, LocalCallEffect> calls;
    for (const auto& call : facts.calls) {
        if (call.instruction == lowir::kNoId ||
            static_cast<std::size_t>(call.instruction) >= body.instructions.size() ||
            !calls.emplace(call.instruction, call).second) return bad();
    }

    // Check the adapter against the actual instruction chains. This also
    // prevents a partial view from silently producing a clean result.
    std::set<lowir::BlockId> seen_blocks;
    std::set<lowir::InstId> seen_instructions;
    for (std::size_t b = 0; b < blocks.size(); ++b) {
        const auto id = body.layout[b];
        if (id == lowir::kNoId || static_cast<std::size_t>(id) >= body.blocks.size() ||
            !seen_blocks.insert(id).second || blocks[b].block != id ||
            liveness.block_ids[b] != id) return bad();
        for (auto t : liveness.live_in[b])
            if (!valid_temp(t, body.temps.size())) return bad();
        for (auto t : liveness.live_out[b])
            if (!valid_temp(t, body.temps.size())) return bad();
        auto next = body.blocks[id].first;
        for (const auto& inst : blocks[b].instructions) {
            if (next == lowir::kNoId ||
                static_cast<std::size_t>(next) >= body.instructions.size() ||
                next != inst.instruction || !seen_instructions.insert(next).second)
                return bad();
            if (!inst.decoded)
                return failure(LiveBorrowStatus::unsupported_instruction);
            for (auto t : inst.uses)
                if (!valid_temp(t, body.temps.size())) return bad();
            for (auto t : inst.definitions)
                if (!valid_temp(t, body.temps.size())) return bad();
            if (calls.count(next) && !inst.call) return bad();
            next = body.instructions[next].next;
        }
        if (next != lowir::kNoId) return bad();
    }
    for (const auto& call : calls)
        if (!seen_instructions.count(call.first)) return bad();

    LowirLiveBorrowUses result;
    result.status = LiveBorrowStatus::complete;
    std::vector<LiveAliasPointer> pointers;
    std::vector<LiveAliasEffect> effects;
    std::vector<LiveAliasReason> reasons;
    constexpr std::size_t maximum_rows = 65536;
    for (std::size_t b = 0; b < blocks.size(); ++b) {
        // The existing CFG solution supplies successor and phi-edge uses.
        // Reverse transfer computes the live set at each instruction.
        TempSet live(liveness.live_out[b].begin(), liveness.live_out[b].end());
        const auto& instructions = blocks[b].instructions;
        for (std::size_t remaining = instructions.size(); remaining != 0;) {
            const auto& inst = instructions[--remaining];
            // A result created by this instruction cannot be an alias that
            // was already live when the instruction began.
            for (auto t : inst.definitions) live.erase(t);

            std::vector<WrittenSlot> writes;
            if (!collect_writes(inst, calls, temp_origins, body.slots.size(), writes))
                return bad();
            if (!writes.empty()) {
                if (writes.size() > maximum_rows-effects.size())
                    return failure(LiveBorrowStatus::resource_limit);
                for (const auto& write : writes) {
                    LiveAliasEffect effect; effect.point = inst.instruction; effect.kind = AliasEffectKind::local_write;
                    effect.origin = write.slot; effect.source.instruction = inst.instruction;
                    effects.push_back(std::move(effect)); reasons.push_back(write.reason);
                }
                for (auto t : live) {
                    if (!body.temps[t].type.is_pointer()) continue;
                    const auto& origin = temp_origins[t];
                    const auto add_pointer = [&](std::uint32_t slot) {
                        LiveAliasPointer pointer; pointer.point = inst.instruction; pointer.temporary = t;
                        pointer.origin = slot; pointer.liveness = kAliasLiveAcross; pointer.source.instruction = inst.instruction;
                        pointers.push_back(std::move(pointer));
                    };
                    if (origin.unknown) add_pointer(kUnknownAliasOrigin);
                    else for (const auto slot : origin.slots) add_pointer(slot);
                    if (pointers.size() > maximum_rows) return failure(LiveBorrowStatus::resource_limit);
                }
            }
            live.insert(inst.uses.begin(), inst.uses.end());
        }
    }
    if (!pointers.empty() && !effects.empty()) {
        const auto pairs = evaluate_live_alias_batch(pointers, effects, requested, 262144);
        result.used = pairs.used;
        if (!pairs) { result.status = LiveBorrowStatus::device_error; result.error = pairs.error; return result; }
        if (pairs.value.truncated) return failure(LiveBorrowStatus::resource_limit);
        for (const auto& pair : pairs.value.candidates) {
            auto reason = reasons[pair.effect_index];
            if (pair.pointer.origin == kUnknownAliasOrigin && reason == LiveAliasReason::local_write)
                reason = LiveAliasReason::uncertain_write;
            result.rows.push_back({pair.pointer.temporary, pair.effect.origin, pair.pointer.point, reason});
        }
    }
    order_rows(result.rows);
    // Multiple write targets may describe the same instruction and slot.
    // Keep the most conservative reason for each reported triple.
    std::vector<LowirLiveBorrowUse> unique;
    for (const auto& row : result.rows) {
        if (!unique.empty() && unique.back().instruction == row.instruction &&
            unique.back().temporary == row.temporary && unique.back().slot == row.slot) {
            if (static_cast<unsigned>(row.reason) > static_cast<unsigned>(unique.back().reason))
                unique.back().reason = row.reason;
        } else {
            unique.push_back(row);
        }
    }
    result.rows = std::move(unique);
    return result;
}

} } // namespace cxc::gpu_compile

#include "gpu_compile/lowir_return_origins.hpp"

#include <algorithm>
#include <tuple>

namespace cxc { namespace gpu_compile {
namespace {
const LowirPointerOriginRow* find_origin_row(const LowirPointerOrigins& origins,
                                            lowir::TempId temp)
{
    const auto it = std::lower_bound(origins.rows.begin(), origins.rows.end(), temp,
        [](const LowirPointerOriginRow& row, lowir::TempId id) { return row.temp < id; });
    return it != origins.rows.end() && it->temp == temp ? &*it : nullptr;
}

void append_origin_evidence(LowirReturnPointerObservation& observation,
                            const lowir::FunctionBody& body,
                            const LowirPointerOrigins& origins)
{
    const auto temp = observation.value_temp;
    if (temp < body.parameter_count) {
        observation.evidence.push_back({ReturnPointerOriginKind::parameter_temp, temp});
        return;
    }

    const auto* row = find_origin_row(origins, temp);
    if (!row) {
        observation.evidence.push_back({ReturnPointerOriginKind::unknown, lowir::kNoId});
        return;
    }

    for (const auto& origin : row->origins) {
        switch (origin.kind) {
        case PointerOriginKind::slot:
            if (origin.id != lowir::kNoId && origin.id < body.slots.size())
                observation.evidence.push_back({ReturnPointerOriginKind::local_slot, origin.id});
            else
                observation.evidence.push_back({ReturnPointerOriginKind::unknown, lowir::kNoId});
            break;
        case PointerOriginKind::global:
            observation.evidence.push_back(origin.id == lowir::kNoId
                ? LowirReturnPointerEvidence{ReturnPointerOriginKind::unknown, lowir::kNoId}
                : LowirReturnPointerEvidence{ReturnPointerOriginKind::global_symbol, origin.id});
            break;
        case PointerOriginKind::nullable:
            observation.evidence.push_back(origin.id == lowir::kNoId
                ? LowirReturnPointerEvidence{ReturnPointerOriginKind::null_pointer, lowir::kNoId}
                : LowirReturnPointerEvidence{ReturnPointerOriginKind::unknown, lowir::kNoId});
            break;
        default:
            observation.evidence.push_back({ReturnPointerOriginKind::unknown, lowir::kNoId});
            break;
        }
    }
    if (row->unknown || observation.evidence.empty())
        observation.evidence.push_back({ReturnPointerOriginKind::unknown, lowir::kNoId});

    auto& evidence = observation.evidence;
    std::sort(evidence.begin(), evidence.end(), [](const LowirReturnPointerEvidence& a,
                                                   const LowirReturnPointerEvidence& b) {
        return std::tie(a.kind, a.id) < std::tie(b.kind, b.id);
    });
    evidence.erase(std::unique(evidence.begin(), evidence.end(),
        [](const LowirReturnPointerEvidence& a, const LowirReturnPointerEvidence& b) {
            return a.kind == b.kind && a.id == b.id;
        }), evidence.end());
}
} // namespace

std::vector<LowirReturnPointerObservation> lowir_return_pointer_origins(
    const lowir::FunctionBody& body, const LowirPointerOrigins& origins)
{
    std::vector<LowirReturnPointerObservation> result;
    std::vector<bool> seen(body.instructions.size(), false);
    for (lowir::BlockId block_id : body.layout) {
        if (block_id >= body.blocks.size()) continue;
        const auto& block = body.blocks[block_id];
        lowir::InstId id = block.first;
        while (id != lowir::kNoId && id < body.instructions.size() && !seen[id]) {
            seen[id] = true;
            const auto& inst = body.instructions[id];
            if (inst.op == lowir::Opcode::Return) {
                const auto value = inst.ops[0];
                if (value.is(lowir::ValueKind::Temp) && value.index < body.temps.size() &&
                    body.temps[value.index].type.is_pointer()) {
                    LowirReturnPointerObservation observation;
                    observation.instruction = id;
                    observation.block = block_id;
                    observation.value_temp = value.index;
                    observation.location = body.location_of(inst);
                    append_origin_evidence(observation, body, origins);
                    result.push_back(std::move(observation));
                }
            }
            if (id == block.last) break;
            id = inst.next;
        }
    }
    std::sort(result.begin(), result.end(), [](const LowirReturnPointerObservation& a,
                                               const LowirReturnPointerObservation& b) {
        return a.instruction < b.instruction;
    });
    return result;
}

} } // namespace cxc::gpu_compile

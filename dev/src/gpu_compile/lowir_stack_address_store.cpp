#include "gpu_compile/lowir_stack_address_store.hpp"

#include <algorithm>
#include <tuple>

namespace cxc { namespace gpu_compile {
namespace {

bool pointer_temp(const lowir::FunctionBody& body, lowir::Value value)
{
    return value.is(lowir::ValueKind::Temp) && value.index < body.temps.size() &&
        body.temps[value.index].type.is_pointer();
}

const LowirPointerOriginRow* find_row(const LowirPointerOrigins& origins, lowir::TempId temp)
{
    const auto it = std::lower_bound(origins.rows.begin(), origins.rows.end(), temp,
        [](const LowirPointerOriginRow& row, lowir::TempId id) { return row.temp < id; });
    return it != origins.rows.end() && it->temp == temp ? &*it : nullptr;
}

} // namespace

std::vector<LowirStackAddressStore> lowir_stack_address_stores(
    const lowir::FunctionBody& body, const LowirPointerOrigins& origins)
{
    std::vector<LowirStackAddressStore> result;
    std::vector<bool> seen(body.instructions.size(), false);
    for (lowir::BlockId block_id : body.layout) {
        if (block_id >= body.blocks.size()) continue;
        const auto& block = body.blocks[block_id];
        lowir::InstId id = block.first;
        while (id != lowir::kNoId && id < body.instructions.size() && !seen[id]) {
            seen[id] = true;
            const auto& inst = body.instructions[id];
            if (inst.op == lowir::Opcode::Store && pointer_temp(body, inst.ops[0])) {
                const auto value_temp = inst.ops[0].index;
                const auto* value_row = find_row(origins, value_temp);
                if (value_row) {
                    const auto address = inst.ops[1];
                    const auto address_temp = address.is(lowir::ValueKind::Temp)
                        ? address.index : lowir::kNoId;
                    const auto* address_row = pointer_temp(body, address)
                        ? find_row(origins, address_temp) : nullptr;
                    bool unknown_destination = !address_row || address_row->unknown ||
                        address_row->origins.empty();
                    for (const auto& slot : value_row->origins) {
                        if (slot.kind != PointerOriginKind::slot || slot.id >= body.slots.size()) continue;
                        LowirStackAddressStore observation;
                        observation.instruction = id;
                        observation.value_temp = value_temp;
                        observation.slot = slot.id;
                        observation.address_temp = address_temp;
                        observation.definite_slot_origin = !value_row->unknown && value_row->origins.size() == 1;
                        observation.location = body.location_of(inst);
                        if (address_row) {
                            for (const auto& target : address_row->origins) {
                                if (target.kind != PointerOriginKind::global) continue;
                                if (target.id == lowir::kNoId) {
                                    unknown_destination = true;
                                    continue;
                                }
                                observation.destination = StackAddressStoreDestination::global;
                                observation.symbol = target.id;
                                result.push_back(observation);
                            }
                        }
                        if (unknown_destination) {
                            observation.destination = StackAddressStoreDestination::unknown;
                            observation.symbol = lowir::kNoId;
                            result.push_back(observation);
                        }
                    }
                }
            }
            if (id == block.last) break;
            id = inst.next;
        }
    }
    std::sort(result.begin(), result.end(), [](const LowirStackAddressStore& a,
                                               const LowirStackAddressStore& b) {
        return std::tie(a.instruction, a.slot, a.destination, a.symbol) <
               std::tie(b.instruction, b.slot, b.destination, b.symbol);
    });
    return result;
}

} } // namespace cxc::gpu_compile

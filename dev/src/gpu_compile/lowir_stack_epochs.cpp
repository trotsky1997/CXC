#include "gpu_compile/lowir_stack_epochs.hpp"

#include <algorithm>
#include <tuple>
#include <unordered_map>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {
struct Allocation
{
    lowir::InstId instruction;
    lowir::InstId restore;
};

struct Save
{
    lowir::TempId temp;
    size_t depth;
};

bool pointer_temp(const lowir::FunctionBody& body, lowir::Value value)
{
    return value.is(lowir::ValueKind::Temp) && value.index < body.temps.size() &&
        body.temps[value.index].type.is_pointer();
}
} // namespace

std::vector<LowirStackEpochAccess> lowir_stack_epoch_accesses(const lowir::FunctionBody& body)
{
    std::vector<LowirStackEpochAccess> findings;
    std::vector<bool> seen(body.instructions.size(), false);
    for (lowir::BlockId block_id : body.layout) {
        if (block_id >= body.blocks.size()) continue;
        const auto& block = body.blocks[block_id];
        std::unordered_map<lowir::TempId, Allocation> allocations;
        std::vector<lowir::TempId> active;
        std::vector<Save> saves;
        lowir::InstId id = block.first;
        while (id != lowir::kNoId && id < body.instructions.size() && !seen[id]) {
            seen[id] = true;
            const auto& inst = body.instructions[id];
            if (inst.op == lowir::Opcode::StackSave) {
                if (inst.result < body.temps.size() && body.temps[inst.result].type.is_pointer())
                    saves.push_back({inst.result, active.size()});
            } else if (inst.op == lowir::Opcode::StackAlloc) {
                if (inst.result < body.temps.size() && body.temps[inst.result].type.is_pointer()) {
                    allocations.emplace(inst.result, Allocation{id, lowir::kNoId});
                    active.push_back(inst.result);
                }
            } else if (inst.op == lowir::Opcode::StackRestore) {
                auto save = saves.end();
                if (pointer_temp(body, inst.ops[0])) {
                    save = std::find_if(saves.begin(), saves.end(), [&](const Save& s) {
                        return s.temp == inst.ops[0].index;
                    });
                }
                if (save == saves.end()) {
                    // An untracked restore can change the stack arbitrarily.
                    allocations.clear();
                    active.clear();
                    saves.clear();
                } else {
                    const size_t depth = save->depth;
                    while (active.size() > depth) {
                        allocations.at(active.back()).restore = id;
                        active.pop_back();
                    }
                    // Later checkpoints may refer to the discarded stack.
                    saves.erase(save + 1, saves.end());
                }
            } else if (inst.op == lowir::Opcode::Load || inst.op == lowir::Opcode::Store) {
                const bool load = inst.op == lowir::Opcode::Load;
                const auto address = inst.ops[load ? 0 : 1];
                if (pointer_temp(body, address)) {
                    const auto it = allocations.find(address.index);
                    if (it != allocations.end() && it->second.restore != lowir::kNoId) {
                        findings.push_back({id, address.index, it->second.instruction, it->second.restore,
                            block_id, body.location_of(inst), load ? StackAccessKind::load : StackAccessKind::store});
                    }
                }
            }
            // Block boundaries, including branch edges, never carry proof.
            if (id == block.last) break;
            id = inst.next;
        }
    }
    std::sort(findings.begin(), findings.end(), [](const LowirStackEpochAccess& a, const LowirStackEpochAccess& b) {
        return std::tie(a.instruction, a.address_temp, a.allocation, a.restore) <
               std::tie(b.instruction, b.address_temp, b.allocation, b.restore);
    });
    return findings;
}

}} // namespace cxc::gpu_compile

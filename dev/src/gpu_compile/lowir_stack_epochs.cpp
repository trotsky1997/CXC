#include "gpu_compile/lowir_stack_epochs.hpp"

#include <algorithm>
#include <stdexcept>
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
// Preserve the actual four-field lexicographic output order. Every visited
// instruction can append at most one finding; no equivalent keys arise.
bool epoch_before(const LowirStackEpochAccess& a, const LowirStackEpochAccess& b)
{
    if (a.instruction != b.instruction) return a.instruction < b.instruction;
    if (a.address_temp != b.address_temp) return a.address_temp < b.address_temp;
    if (a.allocation != b.allocation) return a.allocation < b.allocation;
    return a.restore < b.restore;
}

void sift_epochs(std::vector<LowirStackEpochAccess>& rows, size_t root, size_t end)
{
    // root<end/2 bounds both child arithmetic and access.
    while (root < end / 2) {
        size_t child = root * 2 + 1;
        if (child + 1 < end && epoch_before(rows[child], rows[child + 1])) ++child;
        if (!epoch_before(rows[root], rows[child])) break;
        const LowirStackEpochAccess saved = rows[root];
        rows[root] = rows[child];
        rows[child] = saved;
        root = child;
    }
}

void order_epochs(std::vector<LowirStackEpochAccess>& rows)
{
    const size_t n = rows.size();
    for (size_t root = n / 2; root != 0;) sift_epochs(rows, --root, n);
    for (size_t end = n; end > 1;) {
        --end;
        const LowirStackEpochAccess saved = rows[0];
        rows[0] = rows[end];
        rows[end] = saved;
        sift_epochs(rows, 0, end);
    }
}
} // namespace

std::vector<LowirStackEpochAccess> lowir_stack_epoch_accesses(const lowir::FunctionBody& body)
{
    std::vector<LowirStackEpochAccess> findings;
    // One visited bit per actual instruction; no bit-proxy element owner.
    const size_t instruction_count = body.instructions.size();
    std::vector<uint64_t> seen(instruction_count / 64 + (instruction_count % 64 != 0), uint64_t{0});
    for (lowir::BlockId block_id : body.layout) {
        if (block_id >= body.blocks.size()) continue;
        const auto& block = body.blocks[block_id];
        std::unordered_map<lowir::TempId, Allocation> allocations;
        std::vector<lowir::TempId> active;
        std::vector<Save> saves;
        lowir::InstId id = block.first;
        while (id != lowir::kNoId && id < instruction_count) {
            auto& word = seen[id / 64];
            const uint64_t bit = uint64_t{1} << (id % 64);
            if (word & bit) break;
            word |= bit;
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
                        // Active identities were inserted before publication. Do not
                        // create a missing allocation or continue with false proof.
                        const auto allocation = allocations.find(active.back());
                        if (allocation == allocations.end())
                            throw std::out_of_range("stack epoch allocation identity missing");
                        allocation->second.restore = id;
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
    order_epochs(findings);
    return findings;
}

}} // namespace cxc::gpu_compile

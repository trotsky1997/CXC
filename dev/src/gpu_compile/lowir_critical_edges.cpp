#include "lowir_critical_edges.hpp"

#include <cstddef>
#include <utility>

namespace cxc { namespace gpu_compile {
namespace {

CriticalEdgeResult failure(CriticalEdgeError error, std::string diagnostic)
{
    CriticalEdgeResult result;
    result.error = error;
    result.diagnostic = std::move(diagnostic);
    return result;
}

// PHI inputs are stored as pairs of block and value operands in the
// instruction's extra operand range. Accept either ordering of each pair.
bool phi_pair(lowir::Value a, lowir::Value b, std::uint32_t& predecessor,
              lowir::Value& source)
{
    const bool a_block = a.is(lowir::ValueKind::Block);
    const bool b_block = b.is(lowir::ValueKind::Block);
    if (a_block == b_block) return false;
    predecessor = a_block ? a.index : b.index;
    source = a_block ? b : a;
    return true;
}

} // namespace

CriticalEdgeResult lower_critical_edges(const lowir::FunctionBody& body)
{
    const auto lowered = lower_cfg(body);
    if (!lowered.error.empty())
        return failure(CriticalEdgeError::InvalidCfg, lowered.error);

    const LowirCfg& cfg = lowered.value;
    const std::size_t count = cfg.block_ids.size();
    std::vector<std::size_t> successor_counts(count, 0);
    for (std::uint32_t pred : cfg.predecessors) ++successor_counts[pred];

    CriticalEdgeResult result;
    result.edges.reserve(cfg.predecessors.size());
    for (std::size_t succ = 0; succ < count; ++succ) {
        const std::size_t begin = cfg.predecessor_offsets[succ];
        const std::size_t end = cfg.predecessor_offsets[succ + 1];
        const std::size_t first_edge = result.edges.size();
        for (std::size_t p = begin; p < end; ++p) {
            const std::uint32_t pred = cfg.predecessors[p];
            CriticalEdgeWork edge;
            edge.predecessor = cfg.block_ids[pred];
            edge.successor = cfg.block_ids[succ];
            edge.critical = successor_counts[pred] > 1 && end - begin > 1;
            result.edges.push_back(std::move(edge));
        }

        const lowir::Block& block = body.blocks[cfg.block_ids[succ]];
        if (block.first == lowir::kNoId || block.last == lowir::kNoId ||
            block.first > block.last || block.last >= body.instructions.size())
            return failure(CriticalEdgeError::InvalidInstructionRange,
                           "Placed block has an invalid instruction range");

        for (std::size_t i = block.first; i <= block.last; ++i) {
            const lowir::Instruction& inst = body.instructions[i];
            if (inst.op != lowir::Opcode::Phi) continue;
            if (inst.result == lowir::kNoId)
                return failure(CriticalEdgeError::InvalidPhiDestination,
                               "PHI has no destination temporary");
            if (inst.extra_count % 2 != 0 ||
                static_cast<std::uint64_t>(inst.extra_first) + inst.extra_count > body.operands.size())
                return failure(CriticalEdgeError::InvalidPhiOperands,
                               "PHI has an invalid operand range");

            std::vector<bool> seen(end - begin, false);
            for (std::size_t j = 0; j < inst.extra_count; j += 2) {
                std::uint32_t pred_id = lowir::kNoId;
                lowir::Value source{};
                const std::size_t offset = static_cast<std::size_t>(inst.extra_first) + j;
                if (!phi_pair(body.operands[offset], body.operands[offset + 1], pred_id, source))
                    return failure(CriticalEdgeError::InvalidPhiOperands,
                                   "PHI input must contain one predecessor block and one value");

                std::size_t p = begin;
                for (; p < end; ++p)
                    if (cfg.block_ids[cfg.predecessors[p]] == pred_id) break;
                if (p == end)
                    return failure(CriticalEdgeError::UnknownPhiPredecessor,
                                   "PHI names a block that is not a CFG predecessor");
                if (seen[p - begin])
                    return failure(CriticalEdgeError::DuplicatePhiPredecessor,
                                   "PHI names the same predecessor more than once");
                seen[p - begin] = true;
                result.edges[first_edge + p - begin].transfers.push_back(
                    PhiTransfer{inst.result, source});
            }
            for (bool present : seen)
                if (!present)
                    return failure(CriticalEdgeError::MissingPhiPredecessor,
                                   "PHI lacks an input for a CFG predecessor");
        }
    }
    return result;
}

} } // namespace cxc::gpu_compile

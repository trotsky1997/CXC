#include "lowir_phi_parallel_copy.hpp"

#include <utility>

namespace cxc { namespace gpu_compile {

PhiCopyPlan order_phi_copies(const std::vector<PhiCopyDependency>& dependencies)
{
    PhiCopyPlan result;
    struct Pending {
        bool active = true;
        std::optional<lowir::TempId> source;
        std::optional<PhiScratchId> scratch;
    };
    std::vector<Pending> pending(dependencies.size());
    std::size_t remaining = dependencies.size();

    // Reject ambiguous parallel assignments, including duplicates of a
    // self-copy, before producing any operations.
    for (std::size_t i = 0; i < dependencies.size(); ++i) {
        for (std::size_t j = 0; j < i; ++j) {
            if (dependencies[i].destination == dependencies[j].destination) {
                result.error = PhiCopyError::DuplicateDestination;
                result.diagnostic = "Parallel copies contain a duplicate destination";
                return result;
            }
        }
        pending[i].source = dependencies[i].source_temporary;
        if (pending[i].source && *pending[i].source == dependencies[i].destination) {
            pending[i].active = false;
            --remaining;
        }
    }

    while (remaining != 0) {
        // A destination can be overwritten when no remaining assignment
        // reads its old value. Scan in input order for deterministic ties.
        std::size_t ready = dependencies.size();
        for (std::size_t i = 0; i < dependencies.size(); ++i) {
            if (!pending[i].active)
                continue;
            bool read = false;
            for (std::size_t j = 0; j < dependencies.size(); ++j) {
                if (pending[j].active && pending[j].source &&
                    *pending[j].source == dependencies[i].destination) {
                    read = true;
                    break;
                }
            }
            if (!read) {
                ready = i;
                break;
            }
        }

        if (ready != dependencies.size()) {
            PhiCopy copy;
            copy.destination = dependencies[ready].destination;
            if (pending[ready].scratch) {
                copy.kind = PhiCopyKind::FromScratch;
                copy.scratch = *pending[ready].scratch;
            } else {
                copy.kind = PhiCopyKind::Transfer;
                copy.transfer_index = ready;
            }
            result.copies.push_back(copy);
            pending[ready].active = false;
            --remaining;
            continue;
        }

        // Every remaining destination is read. Save the first one and
        // redirect all reads of its old value to the fresh scratch ID.
        std::size_t first = 0;
        while (!pending[first].active)
            ++first;
        const auto saved = dependencies[first].destination;
        const PhiScratchId scratch = result.scratch_count++;
        PhiCopy save;
        save.kind = PhiCopyKind::SaveTemporary;
        save.source_temporary = saved;
        save.scratch = scratch;
        result.copies.push_back(save);
        for (auto& item : pending) {
            if (item.active && item.source && *item.source == saved) {
                item.source.reset();
                item.scratch = scratch;
            }
        }
    }
    return result;
}

PhiParallelCopyResult plan_phi_parallel_copies(
    const CriticalEdgeResult& critical_edges)
{
    PhiParallelCopyResult result;
    if (!critical_edges) {
        result.error = PhiCopyError::InvalidCriticalEdges;
        result.diagnostic = critical_edges.diagnostic;
        return result;
    }
    result.edges.reserve(critical_edges.edges.size());
    for (const auto& edge : critical_edges.edges) {
        std::vector<PhiCopyDependency> dependencies;
        dependencies.reserve(edge.transfers.size());
        for (const auto& transfer : edge.transfers) {
            std::optional<lowir::TempId> source;
            if (transfer.source.is(lowir::ValueKind::Temp))
                source = std::optional<lowir::TempId>{transfer.source.index};
            dependencies.push_back({transfer.destination, source});
        }
        EdgePhiCopyPlan edge_plan;
        edge_plan.predecessor = edge.predecessor;
        edge_plan.successor = edge.successor;
        edge_plan.critical = edge.critical;
        edge_plan.plan = order_phi_copies(dependencies);
        if (!edge_plan.plan) {
            result.error = edge_plan.plan.error;
            result.diagnostic = edge_plan.plan.diagnostic;
            result.edges.clear();
            return result;
        }
        result.edges.push_back(std::move(edge_plan));
    }
    return result;
}

} } // namespace cxc::gpu_compile

#include "lowir_control_dependence.hpp"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <vector>
#include <utility>

namespace cxc { namespace gpu_compile {
namespace {

using Node = std::uint32_t;
using Adjacency = std::vector<std::vector<Node>>;

// Only the real Node rows and control-dependence triples below use
// this private in-place heap order. No dynamic scratch or STL facade.
// root < end/2 ensures 2*root+1 is valid without overflow.
template<class T,class Less>
void sift_order(std::vector<T>& values, std::size_t root,
                std::size_t end, Less less) {
    while (root < end / 2) {
        std::size_t child = root * 2 + 1;
        if (child + 1 < end && less(values[child], values[child + 1]))
            ++child;
        if (!less(values[root], values[child])) break;
        const T saved = values[root];
        values[root] = values[child];
        values[child] = saved;
        root = child;
    }
}
template<class T,class Less>
void heap_order(std::vector<T>& values, Less less) {
    const std::size_t n = values.size();
    for (std::size_t root = n / 2; root != 0;)
        sift_order(values, --root, n, less);
    for (std::size_t end = n; end > 1;) {
        --end;
        const T saved = values[0];
        values[0] = values[end];
        values[end] = saved;
        sift_order(values, 0, end, less);
    }
}
void sort_unique(std::vector<Node>& nodes) {
    heap_order(nodes, [](Node a, Node b){ return a < b; });
    if (nodes.empty()) return;
    std::size_t out = 1;
    for (std::size_t i = 1; i < nodes.size(); ++i)
        if (nodes[i] != nodes[out - 1])
            nodes[out++] = nodes[i];
    nodes.resize(out);
}

LowirControlDependence failure(const char* diagnostic) {
    LowirControlDependence result;
    result.ok = false;
    result.diagnostic = diagnostic;
    return result;
}

// Store sets as bytes. The extra bit position represents the virtual exit.
using Set = std::vector<std::uint8_t>;

} // namespace

LowirControlDependence lowir_control_dependence(const LowirCfg& cfg) {
    const std::size_t n = cfg.block_ids.size();
    if (n >= std::numeric_limits<Node>::max())
        return failure("Too many CFG nodes for a virtual exit");
    if (cfg.predecessor_offsets.size() != n + 1 ||
        cfg.predecessor_offsets.front() != 0 ||
        cfg.predecessor_offsets.back() != cfg.predecessors.size())
        return failure("Invalid predecessor CSR offsets");
    if ((n == 0 && cfg.entry != LowirCfg::kNoDenseBlock) ||
        (n != 0 && cfg.entry >= n))
        return failure("Invalid CFG entry");

    for (std::size_t i = 0; i < n; ++i) {
        const Node id = cfg.block_ids[i];
        if (id >= cfg.block_to_dense.size() || cfg.block_to_dense[id] != i)
            return failure("Inconsistent CFG block mapping");
        if (cfg.predecessor_offsets[i] > cfg.predecessor_offsets[i + 1] ||
            cfg.predecessor_offsets[i + 1] > cfg.predecessors.size())
            return failure("Invalid predecessor CSR range");
    }
    for (std::size_t id = 0; id < cfg.block_to_dense.size(); ++id) {
        const Node dense = cfg.block_to_dense[id];
        if (dense != LowirCfg::kNoDenseBlock &&
            (dense >= n || cfg.block_ids[dense] != id))
            return failure("Inconsistent reverse CFG block mapping");
    }

    Adjacency predecessors(n), successors(n);
    for (std::size_t to = 0; to < n; ++to) {
        for (std::size_t p = cfg.predecessor_offsets[to];
             p < cfg.predecessor_offsets[to + 1]; ++p) {
            const Node from = cfg.predecessors[p];
            if (from >= n)
                return failure("Predecessor index outside CFG");
            predecessors[to].push_back(from);
        }
        sort_unique(predecessors[to]);
        for (Node from : predecessors[to])
            successors[from].push_back(static_cast<Node>(to));
    }
    // Successors are already sorted and unique because destinations were
    // visited in ascending order and each predecessor list was deduplicated.

    LowirControlDependence result;
    result.cannot_reach_exit.assign(n, 1);
    // Each node is marked before enqueue, including the real exits.
    // At most n nodes can be appended; cursor preserves exact FIFO order.
    std::vector<Node> pending;
    pending.reserve(n);
    result.work_capacity = pending.capacity();
    std::size_t head = 0;
    for (std::size_t i = 0; i < n; ++i) {
        if (successors[i].empty()) {
            result.cannot_reach_exit[i] = 0;
            pending.push_back(static_cast<Node>(i));
        }
    }
    // Reverse reachability from all real exits.
    while (head < pending.size()) {
        const Node node = pending[head++];
        for (Node pred : predecessors[node]) {
            if (result.cannot_reach_exit[pred]) {
                result.cannot_reach_exit[pred] = 0;
                pending.push_back(pred);
            }
        }
    }

    result.reverse_enqueued = pending.size();
    result.reverse_read = head;
    result.reverse_capacity = pending.capacity();

    // The virtual exit is represented internally by n.
    const Node exit = static_cast<Node>(n);
    Adjacency augmented = successors;
    for (std::size_t i = 0; i < n; ++i) {
        if (augmented[i].empty() || result.cannot_reach_exit[i])
            augmented[i].push_back(exit);
    }

    // Greatest fixed point of P(v) = {v} union intersection P(s), where s
    // ranges over augmented successors. P(exit) is fixed to {exit}.
    std::vector<Set> postdom(n + 1, Set(n + 1, 1));
    std::fill(postdom[n].begin(), postdom[n].end(), 0);
    postdom[n][n] = 1;
    bool changed;
    do {
        changed = false;
        for (std::size_t i = n; i-- > 0;) {
            Set next(n + 1, 1);
            for (Node succ : augmented[i]) {
                for (std::size_t j = 0; j <= n; ++j)
                    next[j] = static_cast<std::uint8_t>(next[j] & postdom[succ][j]);
            }
            next[i] = 1;
            // Both rows have exactly n+1 bytes by construction.
            // Compare the actual bounded bytes, stopping on the first
            // inequality; keep the existing atomic row swap/update.
            bool row_changed = false;
            for (std::size_t j = 0; j <= n; ++j) {
                if (next[j] != postdom[i][j]) {
                    row_changed = true;
                    break;
                }
            }
            if (row_changed) {
                postdom[i].swap(next);
                changed = true;
            }
        }
    } while (changed);

    result.postdominators.resize(n);
    result.immediate_postdominator.assign(n, LowirControlDependence::kVirtualExit);
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = 0; j < n; ++j) {
            if (postdom[i][j])
                result.postdominators[i].push_back(static_cast<Node>(j));
        }
        // The immediate postdominator is the strict postdominator whose
        // own postdominator set contains every other strict postdominator.
        bool found = false;
        for (std::size_t candidate = 0; candidate <= n; ++candidate) {
            if (candidate == i || !postdom[i][candidate])
                continue;
            bool closest = true;
            for (std::size_t other = 0; other <= n; ++other) {
                if (other != i && postdom[i][other] && !postdom[candidate][other]) {
                    closest = false;
                    break;
                }
            }
            if (closest) {
                if (found)
                    return failure("Ambiguous immediate postdominator");
                found = true;
                if (candidate != n)
                    result.immediate_postdominator[i] = static_cast<Node>(candidate);
            }
        }
        if (!found)
            return failure("Missing immediate postdominator");
    }

    result.dependents.resize(n);
    result.controllers.resize(n);
    // For each real edge A -> B, walk the postdominator tree from B up
    // to, but excluding, ipdom(A). This includes loop-carried self
    // dependence when the walk reaches A. A direct edge to ipdom(A)
    // contributes nothing.
    for (std::size_t a = 0; a < n; ++a) {
        const Node stop = result.immediate_postdominator[a];
        for (Node b : successors[a]) {
            Node runner = b;
            std::size_t steps = 0;
            while (runner != stop) {
                if (runner == LowirControlDependence::kVirtualExit ||
                    runner >= n || steps++ >= n)
                    return failure("Invalid postdominator tree");
                result.edges.push_back({static_cast<Node>(a), b, runner});
                result.dependents[a].push_back(runner);
                runner = result.immediate_postdominator[runner];
            }
        }
    }
    heap_order(result.edges,
              [](const LowirControlDependenceEdge& a,
                 const LowirControlDependenceEdge& b) {
                  if (a.controller != b.controller) return a.controller < b.controller;
                  if (a.successor != b.successor) return a.successor < b.successor;
                  return a.dependent < b.dependent;
              });
    for (std::size_t a = 0; a < n; ++a) {
        sort_unique(result.dependents[a]);
        for (Node dependent : result.dependents[a])
            result.controllers[dependent].push_back(static_cast<Node>(a));
    }
    return result;
}

} } // namespace cxc::gpu_compile

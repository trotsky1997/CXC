#include "stages.hpp"
#include <utility>

namespace cxc { namespace gpu_compile {

Outcome<std::vector<ByteClass>> classify_cpu(const std::string& source) {
    Outcome<std::vector<ByteClass>> result;
    result.value.reserve(source.size());
    for (unsigned char c : source) {
        ByteClass kind;
        if (c == ' ' || c == '\t' || c == '\v' || c == '\f') kind = ByteClass::space;
        else if (c == '\r' || c == '\n') kind = ByteClass::newline;
        else if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_') kind = ByteClass::identifier;
        else if (c >= '0' && c <= '9') kind = ByteClass::digit;
        else if (c == '\'' || c == '"') kind = ByteClass::quote;
        else if (c == '/') kind = ByteClass::slash;
        else if (c >= 0x80) kind = ByteClass::non_ascii;
        else kind = ByteClass::punctuation;
        result.value.push_back(kind);
    }
    return result;
}

Outcome<FlowResult> flow_cpu(const FlowGraph& graph, std::uint32_t maximum_rounds) {
    Outcome<FlowResult> result;
    std::string error;
    if (!valid_graph(graph, error)) { result.error = error; return result; }
    const std::size_t n = graph.generate.size();
    result.value.values.assign(n, 0);
    if (n == 0) return result;
    if (maximum_rounds == 0) {
        result.error = "flow did not converge within maximum rounds";
        return result;
    }
    // Preserve the synchronous solver's exact wave semantics. A node
    // whose incoming facts did not change would produce the same value:
    // only successors of changed nodes need transfer in the next round.
    // Evaluate the whole active frontier against the immutable prior
    // round; commit changes only after that round's reads are complete.
    std::vector<std::uint32_t> active, next_active;
    active.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        active.push_back(static_cast<std::uint32_t>(i));
        ++result.value.schedule_node_steps;
    }
    std::vector<unsigned char> queued(n, 0);
    std::vector<std::pair<std::uint32_t,std::uint64_t>> changed;
    std::vector<std::uint32_t> offsets, successors;
    for (std::uint32_t round = 1; ; ++round) {
        changed.clear();
        for (const auto node : active) {
            queued[node] = 0;
            ++result.value.schedule_node_steps;
            ++result.value.node_visits;
            std::uint64_t incoming = 0;
            for (std::uint32_t edge = graph.predecessor_offsets[node];
                 edge < graph.predecessor_offsets[node + 1]; ++edge) {
                ++result.value.edge_visits;
                incoming |= result.value.values[graph.predecessors[edge]];
            }
            const auto value = graph.generate[node] | (incoming & ~graph.kill[node]);
            if (value != result.value.values[node])
                changed.push_back(std::pair<std::uint32_t,std::uint64_t>{node,value});
        }
        result.value.rounds = round;
        // An empty active frontier is the original final unchanged
        // round; still charge that logical round exactly.
        if (changed.empty()) return result;
        for (const auto& update : changed) {
            result.value.values[update.first] = update.second;
            ++result.value.schedule_node_steps;
        }
        if (round == maximum_rounds) break;
        // The first changed round that can be followed by another one
        // builds the transpose once. Empty/no-change/zero-budget graphs
        // do not allocate a reverse index.
        if (offsets.empty()) {
            offsets.assign(n+1,0);
            for (auto predecessor : graph.predecessors) {
                ++offsets[predecessor+1];
                ++result.value.schedule_edge_steps;
            }
            for (std::size_t i = 1; i < offsets.size(); ++i) {
                offsets[i] += offsets[i-1];
                ++result.value.schedule_node_steps;
            }
            auto cursor = offsets;
            result.value.schedule_node_steps += cursor.size();
            successors.resize(graph.predecessors.size());
            for (std::size_t node = 0; node < n; ++node) {
                for (auto edge = graph.predecessor_offsets[node];
                     edge < graph.predecessor_offsets[node+1]; ++edge) {
                    successors[cursor[graph.predecessors[edge]]++] = static_cast<std::uint32_t>(node);
                    ++result.value.schedule_edge_steps;
                }
            }
        }
        next_active.clear();
        for (const auto& update : changed) {
            const auto node = update.first;
            for (auto edge = offsets[node]; edge < offsets[node+1]; ++edge) {
                const auto successor = successors[edge];
                ++result.value.schedule_edge_steps;
                if (!queued[successor]) {
                    queued[successor] = 1;
                    next_active.push_back(successor);
                    ++result.value.schedule_node_steps;
                }
            }
        }
        active.swap(next_active);
    }
    result.error = "flow did not converge within maximum rounds";
    return result;
}

} } // namespace cxc::gpu_compile


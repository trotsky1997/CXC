#include "strict_facts.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace cxc { namespace gpu_compile {
namespace {

bool fail(Outcome<StrictFactsResult>& result, const char* message) {
    result.error = message;
    return false;
}

} // namespace

Outcome<StrictFactsResult> analyze_strict_facts(
    const std::vector<StrictNode>& nodes,
    Device requested,
    std::uint32_t maximum_rounds) {
    Outcome<StrictFactsResult> result;
    if (nodes.size() > std::numeric_limits<std::uint32_t>::max()) {
        fail(result, "strict-facts node count exceeds uint32 range");
        return result;
    }

    FlowGraph graph;
    graph.predecessor_offsets.reserve(nodes.size() + 1);
    graph.predecessor_offsets.push_back(0);
    graph.generate.reserve(nodes.size());
    graph.kill.reserve(nodes.size());

    for (std::size_t i = 0; i < nodes.size(); ++i) {
        const StrictNode& node = nodes[i];
        if ((node.generate & node.kill) != 0) {
            fail(result, "strict-facts generate and kill masks overlap");
            return result;
        }
        if (node.predecessors.size() >
            std::numeric_limits<std::uint32_t>::max() - graph.predecessors.size()) {
            fail(result, "strict-facts edge count exceeds uint32 range");
            return result;
        }
        for (std::uint32_t predecessor : node.predecessors) {
            if (predecessor >= nodes.size()) {
                fail(result, "strict-facts predecessor index is out of range");
                return result;
            }
            graph.predecessors.push_back(predecessor);
        }
        graph.generate.push_back(node.generate);
        graph.kill.push_back(node.kill);
        graph.predecessor_offsets.push_back(
            static_cast<std::uint32_t>(graph.predecessors.size()));
    }

    std::string graph_error;
    if (!valid_graph(graph, graph_error)) {
        result.error = graph_error.empty() ? "invalid strict-facts flow graph" : graph_error;
        return result;
    }

    Outcome<FlowResult> solved = solve_flow(graph, requested, maximum_rounds);
    if (!solved) {
        result.error = solved.error;
        result.value.rounds = solved.value.rounds;
        result.value.node_visits = solved.value.node_visits;
        result.value.edge_visits = solved.value.edge_visits;
        result.value.schedule_node_steps = solved.value.schedule_node_steps;
        result.value.schedule_edge_steps = solved.value.schedule_edge_steps;
        return result;
    }
    if (solved.value.values.size() != nodes.size()) {
        fail(result, "strict-facts solver returned an unexpected value count");
        return result;
    }

    StrictFactsResult analysis;
    analysis.used = solved.used;
    analysis.rounds = solved.value.rounds;
    analysis.node_visits = solved.value.node_visits;
    analysis.edge_visits = solved.value.edge_visits;
    analysis.schedule_node_steps = solved.value.schedule_node_steps;
    analysis.schedule_edge_steps = solved.value.schedule_edge_steps;
    analysis.out_facts = solved.value.values;
    analysis.in_facts.resize(nodes.size(), 0);
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        std::uint64_t incoming = 0;
        for (std::uint32_t predecessor : nodes[i].predecessors)
            incoming |= analysis.out_facts[predecessor];
        analysis.in_facts[i] = incoming;

        const std::uint64_t invalid_uses = nodes[i].use_mask & incoming;
        for (std::uint32_t fact_id = 0; fact_id < 64; ++fact_id) {
            const std::uint64_t bit = std::uint64_t{1} << fact_id;
            if ((invalid_uses & bit) != 0) {
                StrictDiagnostic diagnostic;
                diagnostic.node_index = static_cast<std::uint32_t>(i);
                diagnostic.source_byte_offset = nodes[i].source_byte_offset;
                diagnostic.fact_id = fact_id;
                diagnostic.invalid_after_transfer =
                    (analysis.out_facts[i] & bit) != 0;
                analysis.diagnostics.push_back(diagnostic);
            }
        }
    }
    result.value = std::move(analysis);
    result.used = solved.used;
    return result;
}

} } // namespace cxc::gpu_compile

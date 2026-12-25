#include "stages.hpp"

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
    for (std::uint32_t round = 1; round <= maximum_rounds; ++round) {
        std::vector<std::uint64_t> next(n);
        bool changed = false;
        for (std::size_t node = 0; node < n; ++node) {
            ++result.value.node_visits;
            std::uint64_t incoming = 0;
            for (std::uint32_t edge = graph.predecessor_offsets[node];
                 edge < graph.predecessor_offsets[node + 1]; ++edge) {
                ++result.value.edge_visits;
                incoming |= result.value.values[graph.predecessors[edge]];
            }
            next[node] = graph.generate[node] | (incoming & ~graph.kill[node]);
            changed |= next[node] != result.value.values[node];
        }
        result.value.values.swap(next);
        result.value.rounds = round;
        if (!changed) return result;
    }
    result.error = "flow did not converge within maximum rounds";
    return result;
}

} } // namespace cxc::gpu_compile


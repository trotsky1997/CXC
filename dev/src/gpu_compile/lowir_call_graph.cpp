#include "lowir_call_graph.hpp"

#include <algorithm>
#include <functional>
#include <unordered_map>
#include <unordered_set>

namespace cxc { namespace gpu_compile {
namespace {

bool is_call(const lowir::Instruction& instruction)
{
    return instruction.op == lowir::Opcode::Call;
}

lowir::SymbolId direct_callee(const lowir::Instruction& instruction)
{
    return instruction.ops[0].index;
}

}

LowirCallGraph build_lowir_call_graph(const lowir::Program& program)
{
    LowirCallGraph graph;
    std::unordered_set<lowir::SymbolId> definitions;
    for (lowir::SymbolId symbol = 0; symbol < program.symbols.size(); ++symbol) {
        const lowir::Symbol& entry = program.symbols[symbol];
        if (entry.kind == lowir::SymbolKind::FunctionDefinition &&
            entry.detail < program.functions.size() && program.functions[entry.detail].body) {
            definitions.insert(symbol);
            graph.functions.push_back(symbol);
        }
    }

    std::unordered_map<lowir::SymbolId, std::size_t> node_index;
    for (std::size_t i = 0; i < graph.functions.size(); ++i) node_index[graph.functions[i]] = i;
    std::vector<std::vector<std::size_t>> adjacency(graph.functions.size());

    for (lowir::SymbolId caller : graph.functions) {
        const lowir::Symbol& symbol = program.symbols[caller];
        const lowir::FunctionBody& body = *program.functions[symbol.detail].body;
        std::vector<lowir::InstId> order;
        std::vector<uint8_t> seen(body.instructions.size(),0);
        for(auto block:body.layout) if(block<body.blocks.size()) {
            auto id=body.blocks[block].first;
            while(id!=lowir::kNoId && id<body.instructions.size() && !seen[id]) {
                seen[id]=1; order.push_back(id);
                if(id==body.blocks[block].last) break;
                id=body.instructions[id].next;
            }
        }
        for (auto id:order) {
            const lowir::Instruction& instruction = body.instructions[id];
            if (!is_call(instruction)) continue;
            LowirCallEdge edge;
            edge.caller = caller;
            edge.instruction = id;
            if (!instruction.ops[0].is(lowir::ValueKind::Symbol)) {
                edge.target_kind = LowirCallTargetKind::indirect;
            } else {
                edge.callee = direct_callee(instruction);
                if (edge.callee < program.symbols.size()) {
                    const lowir::SymbolKind kind = program.symbols[edge.callee].kind;
                    if (definitions.count(edge.callee)) edge.target_kind = LowirCallTargetKind::defined_function;
                    else if (kind == lowir::SymbolKind::Unresolved) edge.target_kind = LowirCallTargetKind::unresolved;
                    else if(lowir::is_function_kind(kind)) edge.target_kind = LowirCallTargetKind::external_function;
                    else edge.target_kind = LowirCallTargetKind::unresolved;
                } else {
                    edge.target_kind = LowirCallTargetKind::unresolved;
                }
                if (edge.target_kind == LowirCallTargetKind::defined_function)
                    adjacency[node_index[caller]].push_back(node_index[edge.callee]);
            }
            graph.edges.push_back(edge);
        }
    }

    // Tarjan SCC over only proven direct calls to definitions.
    const std::size_t count = graph.functions.size();
    std::vector<int> index(count, -1), low(count, -1);
    std::vector<std::size_t> stack;
    std::vector<uint8_t> on_stack(count, 0);
    std::vector<std::size_t> component_of(count, 0);
    int next = 0;
    std::function<void(std::size_t)> visit = [&](std::size_t v) {
        index[v] = low[v] = next++;
        stack.push_back(v); on_stack[v] = 1;
        for (std::size_t w : adjacency[v]) {
            if (index[w] < 0) { visit(w); low[v] = std::min(low[v], low[w]); }
            else if (on_stack[w]) low[v] = std::min(low[v], index[w]);
        }
        if (low[v] != index[v]) return;
        LowirCallComponent component;
        while (true) {
            std::size_t w = stack.back(); stack.pop_back(); on_stack[w] = 0;
            component.functions.push_back(graph.functions[w]);
            component_of[w] = graph.components.size();
            if (w == v) break;
        }
        bool recursive = component.functions.size() > 1;
        if (!recursive) {
            const std::size_t only = node_index[component.functions.front()];
            for (std::size_t target : adjacency[only]) if (target == only) recursive = true;
        }
        component.kind = recursive ? LowirCallComponentKind::recursive : LowirCallComponentKind::acyclic;
        graph.components.push_back(std::move(component));
    };
    for (std::size_t i = 0; i < count; ++i) if (index[i] < 0) visit(i);

    graph.recursive_edges.reserve(graph.edges.size());
    for (const LowirCallEdge& edge : graph.edges) {
        bool recursive = false;
        if (edge.target_kind == LowirCallTargetKind::defined_function) {
            const std::size_t from = node_index[edge.caller], to = node_index[edge.callee];
            recursive = component_of[from] == component_of[to] &&
                graph.components[component_of[from]].kind == LowirCallComponentKind::recursive;
        }
        graph.recursive_edges.push_back(recursive ? 1 : 0);
    }
    return graph;
}

} }

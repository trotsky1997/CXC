#include "lowir_call_graph.hpp"

#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <utility>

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

void visit(std::size_t v, LowirCallGraph& graph,
           const std::vector<std::vector<std::size_t>>& adjacency,
           const std::unordered_map<lowir::SymbolId, std::size_t>& node_index,
           std::vector<int>& index, std::vector<int>& low,
           std::vector<std::size_t>& stack, std::vector<uint8_t>& on_stack,
           std::vector<std::size_t>& component_of, int& next)
{
    index[v] = low[v] = next++;
    stack.push_back(v); on_stack[v] = 1;
    for (std::size_t w : adjacency[v]) {
        if (index[w] < 0) { visit(w, graph, adjacency, node_index, index, low, stack, on_stack, component_of, next); low[v] = std::min(low[v], low[w]); }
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
        // Every popped member comes from graph.functions, whose index was inserted once.
        const std::size_t only = node_index.find(component.functions.front())->second;
        for (std::size_t target : adjacency[only]) if (target == only) recursive = true;
    }
    component.kind = recursive ? LowirCallComponentKind::recursive : LowirCallComponentKind::acyclic;
    graph.components.push_back(std::move(component));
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
    // The symbol scan visits each ID once; graph.functions contains exactly the
    // definition IDs inserted into definitions. Each key is therefore unique.
    for (std::size_t i = 0; i < graph.functions.size(); ++i) node_index.try_emplace(graph.functions[i], i);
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
                if (edge.target_kind == LowirCallTargetKind::defined_function) {
                    // caller comes from graph.functions; definitions.count above
                    // proved the callee belongs to that very same indexed set.
                    adjacency[node_index.find(caller)->second].push_back(node_index.find(edge.callee)->second);
                }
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
    for (std::size_t i = 0; i < count; ++i) if (index[i] < 0) visit(i, graph, adjacency, node_index, index, low, stack, on_stack, component_of, next);

    graph.recursive_edges.reserve(graph.edges.size());
    for (const LowirCallEdge& edge : graph.edges) {
        bool recursive = false;
        if (edge.target_kind == LowirCallTargetKind::defined_function) {
            // This kind is set only after the membership test above; both IDs
            // were indexed before any edge and no index entry is erased.
            const std::size_t from = node_index.find(edge.caller)->second, to = node_index.find(edge.callee)->second;
            recursive = component_of[from] == component_of[to] &&
                graph.components[component_of[from]].kind == LowirCallComponentKind::recursive;
        }
        graph.recursive_edges.push_back(recursive ? 1 : 0);
    }
    return graph;
}

} }

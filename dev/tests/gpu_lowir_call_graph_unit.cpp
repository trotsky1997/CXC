#include "../src/gpu_compile/lowir_call_graph.hpp"
#include "../src/lowir/builder.h"

#include <cassert>

void test_singleton()
{
    lowir::Program program;
    // The test builds a real typed Program and checks that an empty defined
    // function is retained as an acyclic singleton component.
    const lowir::NameId name = program.names.intern("entry",5);
    const lowir::SymbolId symbol = program.symbol_for(name);
    lowir::Signature signature{};
    signature.result=lowir::Type::scalar(lowir::TypeKind::Void);
    const lowir::SignatureId signature_id = program.add_signature(signature);
    program.declare_function(symbol, lowir::SymbolKind::FunctionDefinition, signature_id);
    program.functions[program.symbols[symbol].detail].body.reset(new lowir::FunctionBody());

    const cxc::gpu_compile::LowirCallGraph graph =
        cxc::gpu_compile::build_lowir_call_graph(program);
    assert(graph.functions.size() == 1);
    assert(graph.functions[0] == symbol);
    assert(graph.edges.empty());
    assert(graph.components.size() == 1);
    assert(graph.components[0].kind == cxc::gpu_compile::LowirCallComponentKind::acyclic);
    assert(graph.components[0].functions.size() == 1);
    assert(graph.components[0].functions[0] == symbol);
}

namespace {
using namespace cxc::gpu_compile;

void append_call(lowir::FunctionBody& body, lowir::ValueKind kind, std::uint32_t id)
{
    lowir::Instruction inst{};
    inst.op = lowir::Opcode::Call;
    inst.ops[0].kind = kind;
    inst.ops[0].index = id;
    inst.next = lowir::kNoId;
    const auto at = static_cast<lowir::InstId>(body.instructions.size());
    body.instructions.push_back(inst);
    lowir::Block block{};
    block.first = at;
    block.last = at;
    body.blocks.push_back(block);
    body.layout.push_back(at);
}

void test_deep_components_and_placed_edges()
{
    constexpr unsigned count = 70;
    lowir::Program program;
    lowir::Signature sig{};
    sig.result = lowir::Type::scalar(lowir::TypeKind::Void);
    const auto signature = program.add_signature(sig);
    const auto external = program.symbol_for(program.names.intern("external", 8));
    program.declare_function(external, lowir::SymbolKind::FunctionDeclaration, signature);
    const auto unresolved = program.symbol_for(program.names.intern("unresolved", 10));
    lowir::SymbolId ids[count]{};
    for (unsigned i = 0; i < count; ++i) {
        if (i == 35) program.symbol_for(program.names.intern("gap", 3));
        const char name[] = {'f', static_cast<char>('0' + i / 10), static_cast<char>('0' + i % 10)};
        ids[i] = program.symbol_for(program.names.intern(name, sizeof(name)));
        program.declare_function(ids[i], lowir::SymbolKind::FunctionDefinition, signature);
        program.functions[program.symbols[ids[i]].detail].body.reset(new lowir::FunctionBody());
    }
    for (unsigned i = 0; i < count; ++i) {
        auto& body = *program.functions[program.symbols[ids[i]].detail].body;
        append_call(body, lowir::ValueKind::Symbol, ids[i + 1 < count ? i + 1 : i - 1]);
        if (i == 0) {
            append_call(body, lowir::ValueKind::Symbol, ids[0]);
            append_call(body, lowir::ValueKind::Symbol, external);
            append_call(body, lowir::ValueKind::Symbol, unresolved);
            lowir::Temp temp{};
            temp.type = lowir::Type::pointer(8);
            temp.def = lowir::kNoId;
            body.temps.push_back(temp);
            append_call(body, lowir::ValueKind::Temp, 0);
            append_call(body, lowir::ValueKind::Symbol, lowir::kNoId);
        }
        body.layout.push_back(0); // Actual duplicate placement cannot duplicate an edge.
    }
    assert(ids[0] != 0 && ids[35] > ids[34] + 1);
    const auto graph = build_lowir_call_graph(program);
    assert(graph.functions.size() == count);
    assert(graph.components.size() == count - 1);
    assert(graph.components[0].kind == LowirCallComponentKind::recursive);
    assert(graph.components[0].functions.size() == 2);
    assert(graph.components[0].functions[0] == ids[69] && graph.components[0].functions[1] == ids[68]);
    for (unsigned c = 1; c < count - 1; ++c) {
        const unsigned i = count - 2 - c;
        assert(graph.components[c].functions.size() == 1);
        assert(graph.components[c].functions[0] == ids[i]);
        assert(graph.components[c].kind == (i == 0 ? LowirCallComponentKind::recursive : LowirCallComponentKind::acyclic));
    }
    for (unsigned i = 0; i < count; ++i)
        assert(graph.functions[i] == ids[i]);

    assert(graph.edges.size() == count + 5 && graph.recursive_edges.size() == graph.edges.size());
    assert(graph.edges[0].caller == ids[0] && graph.edges[0].callee == ids[1]);
    assert(graph.edges[0].instruction == 0 && graph.edges[0].target_kind == LowirCallTargetKind::defined_function);
    assert(!graph.recursive_edges[0]);
    assert(graph.edges[1].caller == ids[0] && graph.edges[1].callee == ids[0]);
    assert(graph.edges[1].instruction == 1 && graph.edges[1].target_kind == LowirCallTargetKind::defined_function);
    assert(graph.recursive_edges[1]);
    assert(graph.edges[2].callee == external && graph.edges[2].target_kind == LowirCallTargetKind::external_function);
    assert(graph.edges[3].callee == unresolved && graph.edges[3].target_kind == LowirCallTargetKind::unresolved);
    assert(graph.edges[4].callee == lowir::kNoId && graph.edges[4].target_kind == LowirCallTargetKind::indirect);
    assert(graph.edges[5].callee == lowir::kNoId && graph.edges[5].target_kind == LowirCallTargetKind::unresolved);
    for (unsigned i = 2; i < 6; ++i) {
        assert(graph.edges[i].caller == ids[0] && graph.edges[i].instruction == i);
        assert(!graph.recursive_edges[i]);
    }
    for (unsigned i = 1; i < count; ++i) {
        const auto& edge = graph.edges[i + 5];
        assert(edge.caller == ids[i] && edge.callee == ids[i + 1 < count ? i + 1 : i - 1]);
        assert(edge.instruction == 0 && edge.target_kind == LowirCallTargetKind::defined_function);
        assert(bool(graph.recursive_edges[i + 5]) == (i >= 68));
    }
}
}

int main()
{
    test_singleton();
    test_deep_components_and_placed_edges();
    return 0;
}

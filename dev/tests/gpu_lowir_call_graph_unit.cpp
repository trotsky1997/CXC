#include "../src/gpu_compile/lowir_call_graph.hpp"
#include "../src/lowir/builder.h"

#include <cassert>

int main()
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
    return 0;
}

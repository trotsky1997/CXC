// SPDX-License-Identifier: Apache-2.0
#include "coff_lowir_leaf.hpp"
#include "coff_leaf_codegen.hpp"
#include "lowir_leaf_codegen.hpp"

namespace cxc::gpu_compile {
Outcome<std::vector<std::uint8_t>> compile_coff_lowir_leaf(
    const lowir::Program& program, lowir::SymbolId symbol, Device requested) {
    Outcome<std::vector<std::uint8_t>> result;
    if(symbol>=program.symbols.size()) {
        result.error="Unknown LowIR function symbol";
        return result;
    }
    const auto& entry=program.symbols[symbol];
    if(entry.kind!=lowir::SymbolKind::FunctionDefinition||!entry.name||entry.name>=program.names.size()) {
        result.error="A named LowIR function definition is required";
        return result;
    }
    if(entry.metadata.role!=ir_model::SR_NONE||
       (entry.metadata.binding!=ir_model::SBM_DEFAULT&&entry.metadata.binding!=ir_model::SBM_STRONG)||
       entry.metadata.visibility!=ir_model::SV_DEFAULT) {
        result.error="COFF leaf emission requires an ordinary externally visible function";
        return result;
    }
    const auto leaf=::gpu_compile::describe_leaf(program,symbol);
    if(leaf.status!=::gpu_compile::LeafStatus::Ok ||
       leaf.target!=::gpu_compile::Target::X86_64 || leaf.abi!=::gpu_compile::Abi::SysV ||
       (leaf.kind!=::gpu_compile::LeafKind::IntegerCompareSelect &&
        leaf.kind!=::gpu_compile::LeafKind::IntegerBlock)) {
        result.error="LowIR function is outside the supported integer leaf ABI subset";
        return result;
    }
    const std::string name(program.spelling(entry.name),program.names.length(entry.name));
    if(leaf.kind==::gpu_compile::LeafKind::IntegerBlock)
        return compile_coff_integer_block(name,leaf.integer_block,requested);
    const auto& ir=leaf.integer_compare_select;
    return compile_coff_compare_select(name,ir.width,ir.predicate,ir.arity,requested);
}
}

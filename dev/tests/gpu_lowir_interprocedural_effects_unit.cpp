#include "gpu_compile/lowir_facts.hpp"
#include "lowir/builder.h"
#include <algorithm>
#include <cassert>
#include <cstring>
#include <sstream>
using namespace cxc::gpu_compile;
namespace {
lowir::NameId name(lowir::Program& program,const char* value) {
    return program.names.intern(value,static_cast<uint32_t>(std::strlen(value)));
}
lowir::SymbolId function(lowir::Program& program,const char* spelling,bool defined=true,
    lowir::Type parameter=lowir::Type::scalar(lowir::TypeKind::Void),
    ir_model::CallEffectsMode effects=ir_model::CFXM_DEFAULT,
    ir_model::CallUnwindMode unwind=ir_model::CUM_DEFAULT) {
    lowir::Signature signature{};
    signature.first_parameter=program.parameters.size();
    signature.result=lowir::Type::scalar(lowir::TypeKind::I32);
    signature.boundary.effects=effects; signature.boundary.unwind=unwind;
    if(!parameter.is_void()) {
        lowir::Parameter value{}; value.name=name(program,"input"); value.type=parameter;
        program.parameters.push_back(value); signature.parameter_count=1;
    }
    const auto symbol=program.symbol_for(name(program,spelling));
    program.declare_function(symbol,defined?lowir::SymbolKind::FunctionDefinition:lowir::SymbolKind::FunctionDeclaration,
        program.add_signature(signature));
    return symbol;
}
void begin(lowir::Program& program,lowir::FunctionBuilder& builder) {
    const auto entry=builder.add_block(name(program,"entry"));
    builder.place_block(entry); builder.set_insertion_block(entry);
}
void constant(lowir::Program& program,lowir::SymbolId symbol) {
    lowir::FunctionBuilder builder(program,symbol); begin(program,builder);
    builder.ret(lowir::Type::scalar(lowir::TypeKind::I32),builder.integer(0)); builder.finish();
}
void call_return(lowir::Program& program,lowir::SymbolId caller,lowir::SymbolId callee,bool pointer=false) {
    lowir::FunctionBuilder builder(program,caller); begin(program,builder);
    builder.set_current_location({name(program,"effects.cpp"),20,4,0});
    const lowir::Value argument=lowir::Value::temp(0);
    const auto value=builder.call(lowir::Type::scalar(lowir::TypeKind::I32),lowir::Value::symbol(callee),
        pointer?&argument:nullptr,pointer?1:0,lowir::kNoId,name(program,"call.result"));
    builder.ret(lowir::Type::scalar(lowir::TypeKind::I32),lowir::Value::temp(value)); builder.finish();
}
const LowirInterproceduralFunctionEffects& effects(const LowirFacts& facts,lowir::SymbolId symbol) {
    const auto& rows=facts.interprocedural_effects.functions;
    const auto found=std::find_if(rows.begin(),rows.end(),[&](const auto& row) { return row.symbol==symbol; });
    assert(found!=rows.end()); return *found;
}
void pure_local_chain_uses_bodies_and_preserves_raw_counts() {
    lowir::Program program;
    const auto leaf=function(program,"leaf"),middle=function(program,"middle"),root=function(program,"root");
    constant(program,leaf); call_return(program,middle,leaf); call_return(program,root,middle);
    const auto facts=analyze_lowir_facts(program,Device::cpu,256);
    const auto& row=effects(facts,root);
    assert(row.body_coverage_complete && row.reachable_definitions.size()==3);
    assert(row.local.calls==1 && row.local.unknown_reads==1 && row.local.unknown_writes==1);
    assert(!row.intrinsic.nonlocal_reads && !row.intrinsic.nonlocal_writes && !row.intrinsic.may_unwind);
    assert(row.propagated.calls && !row.propagated.nonlocal_reads && !row.propagated.nonlocal_writes && !row.propagated.may_unwind);
    for(const auto& call:facts.interprocedural_effects.calls) {
        assert(call.uses_local_summary && !call.may_read && !call.may_write && !call.may_unwind);
        assert(call.source_file=="effects.cpp" && call.location.line==20 && call.location.column==4);
    }
    std::ostringstream output; assert(write_lowir_facts_json(output,facts,"own-program.lowir"));
    assert(output.str().find("\"interproceduralEffects\"")!=std::string::npos);
    assert(output.str().find("\"identity\":\"lowir-symbol-id\"")!=std::string::npos);
    assert(output.str().find("\"nativeStrictLifetime\"")!=std::string::npos);
    assert(output.str().find("\"nativeExceptionFlow\"")!=std::string::npos);
}
void recursive_component_propagates_actual_nonlocal_store_once() {
    lowir::Program program; const auto pointer=lowir::Type::pointer(8);
    const auto a=function(program,"recursive_a",true,pointer),b=function(program,"recursive_b",true,pointer);
    const auto root=function(program,"recursive_root",true,pointer);
    call_return(program,a,b,true);
    {
        lowir::FunctionBuilder builder(program,b); begin(program,builder);
        builder.store(lowir::Type::scalar(lowir::TypeKind::I32),builder.integer(7),lowir::Value::temp(0));
        const lowir::Value argument=lowir::Value::temp(0);
        const auto value=builder.call(lowir::Type::scalar(lowir::TypeKind::I32),lowir::Value::symbol(a),&argument,1,
            lowir::kNoId,name(program,"cycle"));
        builder.ret(lowir::Type::scalar(lowir::TypeKind::I32),lowir::Value::temp(value)); builder.finish();
    }
    call_return(program,root,a,true);
    const auto facts=analyze_lowir_facts(program,Device::cpu,256);
    assert(effects(facts,a).recursive && effects(facts,b).recursive && !effects(facts,root).recursive);
    assert(effects(facts,root).reaches_recursion && effects(facts,root).reachable_definitions.size()==3);
    for(auto symbol:{a,b,root}) {
        const auto& row=effects(facts,symbol);
        assert(row.propagated.nonlocal_writes && !row.propagated.nonlocal_reads);
        assert(!row.propagated.may_unwind && row.body_coverage_complete);
    }
    // A pure self-recursive call has a finite closure; no call-count summation.
    lowir::Program pure;
    const auto self=function(pure,"self"); call_return(pure,self,self);
    const auto self_facts=analyze_lowir_facts(pure,Device::cpu,256);
    const auto& row=effects(self_facts,self);
    assert(row.recursive && row.reachable_definitions.size()==1 && row.local.calls==1);
    assert(!row.propagated.nonlocal_reads && !row.propagated.nonlocal_writes && !row.propagated.may_unwind);
}
void local_stack_access_does_not_become_caller_nonlocal_access() {
    lowir::Program program; const auto leaf=function(program,"stack_leaf"),root=function(program,"stack_root");
    {
        lowir::FunctionBuilder builder(program,leaf); begin(program,builder);
        const auto slot=builder.add_slot(name(program,"owned"),lowir::Type::scalar(lowir::TypeKind::I32));
        auto address=lowir::make_instruction(lowir::Opcode::Addr,lowir::Type::pointer(8));
        address.ops[0]=lowir::Value::slot(slot);
        const auto pointer=builder.append_value(address,lowir::Type::pointer(8),name(program,"address"));
        builder.store(lowir::Type::scalar(lowir::TypeKind::I32),builder.integer(1),lowir::Value::temp(pointer));
        const auto value=builder.load(lowir::Type::scalar(lowir::TypeKind::I32),lowir::Value::temp(pointer),name(program,"loaded"));
        builder.ret(lowir::Type::scalar(lowir::TypeKind::I32),lowir::Value::temp(value)); builder.finish();
    }
    call_return(program,root,leaf);
    const auto facts=analyze_lowir_facts(program,Device::cpu,256);
    const auto& row=effects(facts,root);
    assert(row.propagated.local_reads && row.propagated.local_writes);
    assert(!row.propagated.nonlocal_reads && !row.propagated.nonlocal_writes);
    assert(row.reachable_definitions.size()==2);
}
void nonlocal_boundaries_and_exception_may_effects_remain_coverage_gaps() {
    lowir::Program program;
    const auto external=function(program,"external",false,lowir::Type::scalar(lowir::TypeKind::Void),
        ir_model::CFXM_READONLY,ir_model::CUM_NO);
    const auto local=function(program,"external_wrapper"),root=function(program,"external_root");
    call_return(program,local,external); call_return(program,root,local);
    auto facts=analyze_lowir_facts(program,Device::cpu,256);
    const auto& row=effects(facts,root);
    assert(!row.body_coverage_complete && row.all_nonlocal_boundaries_present && row.uncovered_calls.size()==1);
    assert(row.propagated.nonlocal_reads && !row.propagated.nonlocal_writes && !row.propagated.may_unwind);
    const auto& gap=facts.interprocedural_effects.calls[row.uncovered_calls[0]];
    assert(gap.callee==external && gap.target_kind==LowirCallTargetKind::external_function && !gap.uses_local_summary);
    // The same declared external's ordinary unwind mode is a may-unwind fact.
    program.signatures[program.functions[program.symbols[external].detail].signature].boundary.unwind=ir_model::CUM_DEFAULT;
    facts=analyze_lowir_facts(program,Device::cpu,256);
    assert(effects(facts,root).propagated.may_unwind && !effects(facts,root).body_coverage_complete);
}
void unresolved_and_indirect_calls_keep_real_target_coverage() {
    lowir::Program program;
    const auto unresolved=program.symbol_for(name(program,"not_defined_here"));
    const auto caller=function(program,"unknown_caller"); call_return(program,caller,unresolved);
    const auto facts=analyze_lowir_facts(program,Device::cpu,256);
    const auto& row=effects(facts,caller);
    assert(!row.body_coverage_complete && !row.all_nonlocal_boundaries_present);
    assert(row.propagated.nonlocal_reads && row.propagated.nonlocal_writes && row.propagated.may_unwind);
    assert(facts.interprocedural_effects.calls[0].target_kind==LowirCallTargetKind::unresolved);
    lowir::Program indirect;
    const auto id=function(indirect,"indirect",true,lowir::Type::pointer(8));
    lowir::Signature signature{}; signature.result=lowir::Type::scalar(lowir::TypeKind::I32);
    signature.boundary.effects=ir_model::CFXM_READNONE; signature.boundary.unwind=ir_model::CUM_NO;
    const auto boundary=indirect.add_signature(signature);
    lowir::FunctionBuilder builder(indirect,id); begin(indirect,builder);
    const auto value=builder.call(signature.result,lowir::Value::temp(0),nullptr,0,boundary,name(indirect,"indirect_result"));
    builder.ret(signature.result,lowir::Value::temp(value)); builder.finish();
    const auto indirect_facts=analyze_lowir_facts(indirect,Device::cpu,256);
    const auto& selected=effects(indirect_facts,id);
    assert(!selected.body_coverage_complete && selected.all_nonlocal_boundaries_present);
    assert(!selected.propagated.nonlocal_reads && !selected.propagated.nonlocal_writes && !selected.propagated.may_unwind);
    assert(indirect_facts.interprocedural_effects.calls[0].target_kind==LowirCallTargetKind::indirect);
    assert(indirect_facts.interprocedural_effects.calls[0].callee==lowir::kNoId);
}
void unavailable_local_material_cannot_claim_purity() {
    lowir::Program program; const auto leaf=function(program,"missing_summary"),root=function(program,"root");
    constant(program,leaf); call_return(program,root,leaf);
    const auto facts=analyze_lowir_facts(program,Device::cpu,256);
    std::vector<LowirFunctionEffectInput> inputs;
    for(const auto& function:facts.functions) {
        LowirFunctionEffectInput input; input.symbol=function.symbol; input.available=function.symbol!=leaf;
        input.local=function.effect_summary; input.calls=function.local.calls; input.exceptions=function.local.exception_sites;
        inputs.push_back(std::move(input));
    }
    const auto result=analyze_lowir_interprocedural_effects(program,facts.call_graph,inputs);
    assert(!result.body_coverage_complete);
    const auto found=std::find_if(result.functions.begin(),result.functions.end(),[&](const auto& value) { return value.symbol==root; });
    assert(found!=result.functions.end() && found->propagated.nonlocal_reads && found->propagated.nonlocal_writes);
    assert(!result.calls[0].uses_local_summary && result.calls[0].unavailable_definition);
}
void detached_instruction_storage_is_not_a_call_edge() {
    lowir::Program program; const auto id=function(program,"laid_out");
    constant(program,id);
    const auto foreign=program.symbol_for(name(program,"detached_unresolved"));
    auto detached=lowir::make_instruction(lowir::Opcode::Call,lowir::Type::scalar(lowir::TypeKind::I32));
    detached.ops[0]=lowir::Value::symbol(foreign);
    program.functions[program.symbols[id].detail].body->instructions.push_back(detached);
    const auto facts=analyze_lowir_facts(program,Device::cpu,256);
    assert(facts.call_graph.edges.empty());
    assert(effects(facts,id).body_coverage_complete && !effects(facts,id).propagated.calls);
}
}
int main() {
    pure_local_chain_uses_bodies_and_preserves_raw_counts();
    recursive_component_propagates_actual_nonlocal_store_once();
    local_stack_access_does_not_become_caller_nonlocal_access();
    nonlocal_boundaries_and_exception_may_effects_remain_coverage_gaps();
    unresolved_and_indirect_calls_keep_real_target_coverage();
    unavailable_local_material_cannot_claim_purity();
    detached_instruction_storage_is_not_a_call_edge();
}

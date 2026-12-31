// SPDX-License-Identifier: Apache-2.0
#include "native/object/native_program_candidate_machine.hpp"
#include "gpu_compile/native_program_scope_evaluation.hpp"
#include "gpu_compile/lowir_facts.hpp"
#include "lowir/validator.h"
#include "native/select/selector.h"
#include "native/object/native_strict_abi.h"
#include "sema/analyzer.h"
#include "sema/native_expected_source_observer.h"
#include "driver/host_environment.h"
#include "syntax/syntax_unit.h"
#include "lex/language_mode.h"
#include <iostream>
#include <stdexcept>
#include <string>
namespace {
using namespace cxc::gpu_compile;
void require(bool b,const char* message){if(!b)throw std::runtime_error(message);}
NativeProgramSourceUnitCapture lower_actual_unit(lower::ProgramLowering& lowering,
        NativeProgramUnitSites& sites,const char* path,const char* sdk,const char* runtime,unsigned index) {
    // Real selected ordinary source profile corresponding to explicit
    // -fno-exceptions, no host include paths. This host source/LowIR
    // fixture observes identities, not a production Strict check.
    PreprocessorOptions o;const auto mode=ReadLanguageMode("c++23");
    o.strict=mode.strict;o.cxx_edition=mode.edition;o.cxx_freestanding=true;
    o.literals=static_cast<NumberDialect>(static_cast<uint16_t>(HostedNumberDialect(o.cxx_edition))&
        ~number_syntax::QuadSuffix);
    o.modes.exceptions=false;
    std::string error;
    if(!driver::add_host_environment(o,native::Target::Linux,driver::StandardIncludes::None,"",error))
        throw std::runtime_error(error);
    driver::configure_target_environment(o,native::Target::Linux,false);
    require(o.system_include_paths.empty(),"unexpected host include paths");
    o.include_paths.push_back(runtime);
    const std::string root=sdk;
    o.system_include_paths={root+"/sysroot/usr/include",
        root+"/sysroot/usr/lib/cxc/freestanding-headers/include"};
    driver::prune_include_paths(o);
    syntax::SyntaxUnit unit(o,path);
    if(!unit.parse())throw std::runtime_error(unit.error());
    sema::SemanticGraph graph(o.plain_char_unsigned,o.target);
    graph.names.reserve(unit.counters().bindings);
    sema::Analyzer analyzer(graph,unit.identifiers(),sema::AnalysisMode::Semantics);
    analyzer.set_source_language(o);analyzer.set_hosted(o.hosted);analyzer.set_host_objects(false);
    analyzer.set_number_dialect(o.literals);analyzer.set_cxx_edition(o.cxx_edition,o.diagnose_cxx_extensions());
    analyzer.set_exceptions(o.modes.exceptions);analyzer.set_source_positions(&unit.positions());
    analyzer.analyze(unit.tree());
    std::vector<lower::ProgramLowering::DefinitionIdentity> definitions;
    sema::NativeExpectedProviderPlan provider;
    sema::NativeExpectedProjectionPlan caller;
    sema::NativeExpectedLayoutSource layout;
    sites.source=path;
    if(index==0) {
        require(sema::BuildNativeExpectedProviderPlan(unit.tree(),graph,unit.builtin_begin(),unit.builtin_end(),provider),
            "actual provider plan");
        layout=sema::ObserveNativeExpectedProviderLayout(unit.tree(),graph,provider);
        require(layout.observed(),layout.error);
    } else {
        sema::NativeExpectedProjectionDiagnostic diagnostic;
        const auto request=[&](const sema::Type* t,uint64_t& size,uint64_t& align){
            return analyzer.object_layout(t,size,align);
        };
        require(sema::BuildNativeExpectedProjectionPlan(unit.tree(),graph,unit.builtin_begin(),unit.builtin_end(),
            caller,diagnostic,request),"actual caller projection plan");
    }
    lowering.lower_unit(unit.tree(),graph,analyzer,&definitions,nullptr,nullptr,nullptr,nullptr,
        nullptr,index?&caller:nullptr,index?nullptr:&provider,&sites);
    if(index==0) {
        auto& row=sites.provider_layout;
        row.error=layout.error;row.values=layout.values;
        row.symbol=lowering.existing_variable_symbol(layout.variable);row.queries=6;
        row.line=unit.positions().line_of(layout.location);row.column=unit.positions().column_of(layout.location);
    }
    auto result=capture_native_program_source_unit(lowering,sites,definitions,index,
        index?nullptr:&provider,index?&caller:nullptr,index?nullptr:&layout);
    std::cout<<"unit="<<index<<" observed="<<result.observed()<<" failure="<<(result.error?result.error:"none")
        <<" definitions="<<result.definitions<<std::endl;
    require(result.observed(),result.error);
    // Unit, semantic graph, analyzer, actual pointer plans and definition
    // identities all die here. Only numeric candidate capture survives.
    return result;
}
}
int main(int argc,char** argv) {
    if(argc!=5)return 2;
    try {
        using namespace lowir;using native::NativeProgramCandidateMachineGate;
        Program p;lower::ProgramLowering lowering(p);
        lowering.set_object_mode(true);lowering.set_host_objects(false);
        lowering.set_exceptions(false);lowering.set_optimizing(true);
        lowering.set_c_constant_demand(true);lowering.set_debug_locations(true);
        NativeProgramSites sites;
        const auto provider=lower_actual_unit(lowering,sites[0],argv[1],argv[3],argv[4],0);
        const auto caller=lower_actual_unit(lowering,sites[1],argv[2],argv[3],argv[4],1);
        lowering.finish();
        const auto bridge=join_native_program_source_bridge(p,sites,provider,caller);
        require(bridge.observed(),bridge.error);
        Diagnostic invalid;
        require(validate_constructed_program(p,invalid),"actual candidate LowIR validation");
        const auto facts=analyze_lowir_facts(p,Device::cpu);
        NativeProgramCallerAbiSeal seal;
        require(evaluate_native_program_preopt_scope(p,facts,sites,seal),"actual preopt evaluation");
        require(!native_program_source_bridge_preopt(p,bridge,seal),"actual preopt bridge");
        using native::Target;using native::EhModel;
        auto bind=[&](const auto& b,const auto& s,bool strict=true,bool no_eh=true,
                      Device device=Device::cpu,int opt=0,bool stream=false,bool assembly=false) {
            return NativeProgramCandidateMachineGate::bind(p,b,s,Target::Linux,device,
                EhModel::Course,opt,strict,no_eh,stream,assembly);
        };
        auto gate=bind(bridge,seal);require(gate.observed(),gate.error());
        require(!NativeProgramCandidateMachineGate::final_admission,"candidate admission");
        unsigned refusals=0;
        auto reject=[&](bool accepted,const char* reason){require(!accepted,reason);++refusals;};
        reject(bind(bridge,seal,false).observed(),"non-Strict profile");
        reject(bind(bridge,seal,true,false).observed(),"EH profile");
        reject(bind(bridge,seal,true,true,Device::gpu).observed(),"non-CPU profile");
        reject(bind(bridge,seal,true,true,Device::cpu,1).observed(),"optimized profile");
        reject(bind(bridge,seal,true,true,Device::cpu,0,true).observed(),"streaming profile");
        reject(bind(bridge,seal,true,true,Device::cpu,0,false,true).observed(),"assembly profile");
        Program other;
        reject(NativeProgramCandidateMachineGate::bind(other,bridge,seal,Target::Linux,Device::cpu,
            EhModel::Course,0,true,true,false,false).observed(),"other Program");
        auto changed=seal;changed.sites[0].slot=kNoId;
        reject(bind(bridge,changed).observed(),"wrong preopt owner slot");
        auto copied=seal;
        reject(gate.role(p,copied,bridge.caller)!=NativeProgramEntryRole::none,"different seal");
        reject(gate.role(p,seal,bridge.layout)!=NativeProgramEntryRole::none,"layout as function");
        // Actual production selector configuration for the selected O0 CPU
        // Course object profile. No synthetic MIR or ABI rows.
        native::Selector selector(p);
        selector.set_target(Target::Linux);selector.set_static_elf_tls(true);
        selector.set_eh_model(EhModel::Course);selector.set_position_independent(false);
        selector.set_optimization_level(0);selector.set_sse2(true);
        selector.set_jump_tables(true);selector.set_kernel_model(false);
        unsigned providers=0,tags=0,callers=0,params=0,returns=0,calls=0,register_args=0;
        auto sig_of=[&](SymbolId id){return p.functions[p.symbols[id].detail].signature;};
        for(SymbolId id=0;id<p.symbols.size();++id) {
            if(p.symbols[id].kind!=SymbolKind::FunctionDefinition)continue;
            native::Function mir;mir.record_abi_calls=true;selector.select(id,mir);
            const auto observed=gate.observe(p,seal,id,mir);
            require(observed.observed(),observed.error());
            const auto& row=observed.entry();
            params+=row.parameters;returns+=row.returns;calls+=row.direct_calls;
            auto first=[&](SymbolId target) {
                const auto sig=sig_of(target);const auto& param=p.parameters[p.signatures[sig].first_parameter];
                return observed.first_parameter(p,mir,id,target,sig,0,param);
            };
            if(row.role==NativeProgramEntryRole::provider) {
                native::NativeStrictExpectedProviderAbiIdentity own{id};
                const auto generic=native::ValidateNativeStrictAbi(p,id,mir,nullptr,&own);
                require(generic.supported()&&generic.functions==1,"existing provider own generic proof");
                reject(first(id),"provider gate must not replace generic own proof");
                ++providers;
            }else if(row.role==NativeProgramEntryRole::caller) {
                require(observed.calls().observed()&&observed.calls().calls==8,"actual selected calls");
                register_args+=observed.calls().register_arguments;
                for(auto pr:bridge.providers)require(first(pr),"selected provider p0");
                require(first(bridge.tag),"selected tag p0");
                const auto sig=sig_of(bridge.providers[0]);
                const auto& param=p.parameters[p.signatures[sig].first_parameter];
                reject(observed.first_parameter(p,mir,id,bridge.providers[0],sig,1,param),"wrong index");
                reject(observed.first_parameter(p,mir,id,bridge.providers[0],sig_of(bridge.tag),0,param),"wrong signature");
                reject(observed.first_parameter(p,mir,bridge.tag,bridge.providers[0],sig,0,param),"wrong own id");
                auto fake_param=param;
                reject(observed.first_parameter(p,mir,id,bridge.providers[0],sig,0,fake_param),"copied parameter");
                native::Function different;
                reject(observed.first_parameter(p,different,id,bridge.providers[0],sig,0,param),"different MIR");
                auto generic=native::ValidateNativeStrictAbi(p,id,mir);
                require(generic.unsupported=="ABI parameter outside fixed direct scalar boundary","real existing caller refusal");
                // Mutate the actual selected call plan only, then restore.
                const auto lowir_call=mir.abi_calls[0].lowir_instruction;
                mir.abi_calls[0].lowir_instruction=kNoId;
                reject(gate.observe(p,seal,id,mir).observed(),"wrong selected call identity");
                mir.abi_calls[0].lowir_instruction=lowir_call;
                const auto mask=mir.abi_calls[0].argument_mask;
                mir.abi_calls[0].argument_mask=0;
                reject(gate.observe(p,seal,id,mir).observed(),"wrong selected call mask");
                mir.abi_calls[0].argument_mask=mask;
                require(gate.observe(p,seal,id,mir).observed(),"caller restoration");
                ++callers;
            }else if(row.role==NativeProgramEntryRole::tag) {
                require(first(id),"selected tag own p0");
                reject(first(bridge.providers[0]),"tag outgoing provider");
                const auto generic=native::ValidateNativeStrictAbi(p,id,mir);
                require(generic.unsupported=="ABI parameter outside fixed direct scalar boundary","real existing tag refusal");
                ++tags;
            }else require(false,"unexpected actual role");
        }
        require(providers==3&&callers==1&&tags==1&&params==7&&returns==9&&calls==8&&register_args==12,
            "actual selected coverage");
        std::cout<<"NATIVE_PROGRAM_CANDIDATE_MACHINE_UNIT_PASS providers="<<providers<<" caller="<<callers
                 <<" tag="<<tags<<" parameters="<<params<<" returns="<<returns<<" calls="<<calls
                 <<" registerArguments="<<register_args<<" refusals="<<refusals<<"\n";
    } catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}

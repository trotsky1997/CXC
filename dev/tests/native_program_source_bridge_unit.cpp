// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/native_program_source_bridge.hpp"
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
        lowir::Program p;lower::ProgramLowering lowering(p);
        lowering.set_object_mode(true);lowering.set_host_objects(false);
        lowering.set_exceptions(false);lowering.set_optimizing(true);
        lowering.set_c_constant_demand(true);lowering.set_debug_locations(true);
        NativeProgramSites sites;
        const auto provider=lower_actual_unit(lowering,sites[0],argv[1],argv[3],argv[4],0);
        const auto caller=lower_actual_unit(lowering,sites[1],argv[2],argv[3],argv[4],1);
        lowering.finish();
        const auto positive=join_native_program_source_bridge(p,sites,provider,caller);
        std::cout<<"join observed="<<positive.observed()<<" failure="<<(positive.error?positive.error:"none")
            <<" caller="<<positive.caller<<" tag="<<positive.tag<<" layout="<<positive.layout<<std::endl;
        require(positive.observed(),positive.error);
        require(!NativeProgramSourceBridge::final_admission,"unexpected admission");
        const auto refused=[&](const NativeProgramSourceUnitCapture& a,const NativeProgramSourceUnitCapture& b) {
            require(!join_native_program_source_bridge(p,sites,a,b).observed(),"wrong source identity accepted");
        };
        lowir::Program other;require(!join_native_program_source_bridge(other,sites,provider,caller).observed(),"other Program");
        refused(caller,provider);
        auto changed=provider;changed.functions[1]=changed.functions[0];refused(changed,caller);
        changed=caller;changed.functions[0]=provider.functions[0];refused(provider,changed);
        changed=caller;changed.reads[0].field.instruction=changed.reads[1].field.instruction;refused(provider,changed);
        changed=caller;++changed.reads[0].field.width;refused(provider,changed);
        changed=caller;changed.owners[1].slot=changed.owners[0].slot;refused(provider,changed);
        changed=caller;for(const auto id:positive.providers)if(id!=changed.owners[0].provider){
            changed.owners[0].provider=id;break;}refused(provider,changed);
        changed=provider;changed.layout=provider.functions[0].symbol;refused(changed,caller);
        changed=provider;changed.program=nullptr;refused(changed,caller);
        // Controlled mutations of actual finished Program identities, then
        // exact restoration. No fabricated successful source/LowIR rows.
        auto extra=p.symbols[positive.caller];p.symbols.push_back(extra);refused(provider,caller);p.symbols.pop_back();
        extra=p.symbols[positive.layout];p.symbols.push_back(extra);refused(provider,caller);p.symbols.pop_back();
        const auto restored=join_native_program_source_bridge(p,sites,provider,caller);
        require(restored.observed()&&restored.caller==positive.caller&&restored.tag==positive.tag&&
            restored.layout==positive.layout&&restored.providers==positive.providers,"restoration");
        std::cout<<"NATIVE_PROGRAM_SOURCE_BRIDGE_UNIT_PASS five definitions four owners six reads twelve refusals\n";
    } catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}

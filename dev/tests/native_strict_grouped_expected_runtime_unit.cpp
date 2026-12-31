// SPDX-License-Identifier: Apache-2.0
#include "sema/native_strict_grouped_expected_runtime.h"
#include "sema/native_expected_source_observer.h"
#include "syntax/syntax_unit.h"
#include "lex/language_mode.h"
#include "driver/host_environment.h"
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
void require(bool b,const char* what){if(!b)throw std::runtime_error(what);}
struct Parsed {
    PreprocessorOptions options;
    syntax::SyntaxUnit unit;
    sema::SemanticGraph graph;
    sema::Analyzer analyzer;
    std::vector<const sema::FunctionEntity*> definitions;
    sema::NativeExpectedProviderPlan provider;
    sema::NativeExpectedProjectionPlan caller;
    bool is_provider;
    static PreprocessorOptions configure(const char* sdk,const char* runtime) {
        PreprocessorOptions o;
        const auto mode=ReadLanguageMode("c++23");
        o.strict=mode.strict;o.cxx_edition=mode.edition;o.cxx_freestanding=true;
        o.literals=static_cast<NumberDialect>(static_cast<uint16_t>(HostedNumberDialect(o.cxx_edition))&
            ~number_syntax::QuadSuffix);
        o.modes.exceptions=true;
        std::string profile_error;
        if(!driver::add_host_environment(o,native::Target::Linux,driver::StandardIncludes::None,"",profile_error))
            throw std::runtime_error(profile_error);
        driver::configure_target_environment(o,native::Target::Linux,false);
        require(o.system_include_paths.empty(),"unexpected implicit host include paths");
        o.include_paths.push_back(runtime);
        const std::string root=sdk;
        o.system_include_paths={root+"/sysroot/usr/include",
            root+"/sysroot/usr/lib/cxc/freestanding-headers/include"};
        driver::prune_include_paths(o);
        return o;
    }
    Parsed(const char* path,const char* sdk,const char* runtime,bool p)
        :options(configure(sdk,runtime)),unit(options,path),graph(options.plain_char_unsigned,options.target),
         analyzer(graph,unit.identifiers(),sema::AnalysisMode::Semantics),is_provider(p) {
        if(!unit.parse())throw std::runtime_error(unit.error());
        graph.names.reserve(unit.counters().bindings);
        analyzer.set_source_language(options);analyzer.set_hosted(options.hosted);
        analyzer.set_host_objects(false);analyzer.set_number_dialect(options.literals);
        analyzer.set_cxx_edition(23,options.diagnose_cxx_extensions());
        analyzer.set_exceptions(options.modes.exceptions);analyzer.set_source_positions(&unit.positions());
        analyzer.analyze(unit.tree());
        // The actual source-level function definitions, not a list derived
        // from the proposed plan. Current fixtures have only direct
        // nonmember source functions; namespaces/linkages are traversed.
        std::vector<const syntax::Decl*> pending;
        for(const auto* d:unit.tree().declarations)pending.push_back(d);
        while(!pending.empty()) {
            const auto* d=pending.back();pending.pop_back();require(d,"missing declaration");
            if(d->kind==syntax::DeclKind::Namespace)
                for(const auto* c:static_cast<const syntax::NamespaceDecl*>(d)->declarations)pending.push_back(c);
            else if(d->kind==syntax::DeclKind::Linkage)
                for(const auto* c:static_cast<const syntax::LinkageDecl*>(d)->declarations)pending.push_back(c);
            else if(d->kind==syntax::DeclKind::Function) {
                const auto* f=static_cast<const syntax::FunctionDecl*>(d);
                if(!f->body.body&&!f->body.try_block&&!f->body.ctor_initializer)continue;
                require(f->declared&&f->declared->entity&&
                    f->declared->entity->kind==sema::EntityKind::Function,"definition identity");
                definitions.push_back(static_cast<const sema::FunctionEntity*>(f->declared->entity));
            }
        }
        if(p)require(sema::BuildNativeExpectedProviderPlan(unit.tree(),graph,unit.builtin_begin(),unit.builtin_end(),provider),
            "actual provider plan refused");
        else {
            sema::NativeExpectedProjectionDiagnostic diagnostic;
            const auto layout=[&](const sema::Type* t,uint64_t& size,uint64_t& align){
                return analyzer.object_layout(t,size,align);
            };
            require(sema::BuildNativeExpectedProjectionPlan(unit.tree(),graph,unit.builtin_begin(),unit.builtin_end(),
                caller,diagnostic,layout),"actual caller plan refused");
        }
    }
    sema::NativeStrictGroupedExpectedRuntime observe()const {
        return sema::observe_grouped_expected_runtime(graph,analyzer,definitions,
            is_provider?&provider:nullptr,is_provider?nullptr:&caller);
    }
};
void report(const char* label,const sema::NativeStrictGroupedExpectedRuntime& r) {
    std::cout<<label<<" observed="<<r.observed()<<" failure="<<(r.error?r.error:"none")
        <<" definitions="<<r.source_definitions<<" roles="<<r.roles<<" external="<<r.external_providers
        <<" root="<<r.root_demands<<" member="<<r.member_demands<<" distinct="<<r.distinct_demands
        <<" lists="<<r.lists<<" guardTrapEdges="<<r.guard_trap_edges<<std::endl;
}
// First refusal investigation only. Read actual caller demand identities
// and the direct call location in the already selected getter body.
// DemandList has no location of its own; do not invent one.
void caller_telemetry(Parsed& p) {
    std::vector<const sema::FunctionEntity*> roles;
    const auto add=[&](const sema::FunctionEntity* f){
        if(!f)return;
        for(const auto* v:roles)if(v==f)return;
        roles.push_back(f);
    };
    for(const auto& r:p.caller.reads) {
        add(r.function);add(r.callee);add(r.getter);add(r.boolean_getter);
        for(const auto* f:r.lexical_dtors)add(f);
    }
    const auto name=[](const sema::FunctionEntity* f){return f&&f->label?f->label:"<none>";};
    const auto location=[&](uint32_t loc) {
        if(loc!=UINT32_MAX)std::cout<<p.unit.positions().file_of(loc)<<':'
            <<p.unit.positions().line_of(loc)<<':'<<p.unit.positions().column_of(loc);
        else std::cout<<"unavailable";
    };
    const auto print=[&](const sema::FunctionEntity* owner,const sema::DemandList* node) {
        unsigned n=0;
        for(;node&&n<512;node=node->next,++n) {
            const auto* f=node->function;bool known=false;
            for(const auto* v:roles)if(v==f)known=true;
            std::cout<<"demand owner="<<name(owner)<<" ownerEntity="<<owner<<" node="<<node
                <<" function="<<name(f)<<" entity="<<f<<" known="<<known<<" call="<<node->call;
            if(f) {
                const auto* type=f->type?f->type->canonical:nullptr;
                std::cout<<" scope="<<f->owner<<" scopeKind="<<(f->owner?unsigned(f->owner->kind):255)
                    <<" scopeEntity="<<(f->owner?f->owner->entity:nullptr)
                    <<" builtin="<<unsigned(f->builtin)<<" defined="<<f->defined<<" body="<<f->body
                    <<" type="<<type<<" typeKind="<<(type?unsigned(type->kind):255)
                    <<" params="<<(type?type->param_count:0)
                    <<" returnKind="<<(type&&type->element?unsigned(type->element->kind):255)
                    <<" returnFundamental="<<(type&&type->element&&type->element->kind==sema::TypeKind::Fundamental?
                        unsigned(type->element->fundamental):255)<<" definition=";
                location(f->definition_location);
            }
            // Recover only a genuinely matching direct CallExpr in the
            // selected getter's actual checked if/then statement.
            if(owner&&owner->body&&owner->body->body)for(const auto* stmt:owner->body->body->items) {
                if(!stmt||stmt->kind!=syntax::StmtKind::If)continue;
                const auto* branch=static_cast<const syntax::IfStmt*>(stmt);
                if(!branch->then_branch||branch->then_branch->kind!=syntax::StmtKind::Expression)continue;
                const auto* call=static_cast<const syntax::ExpressionStmt*>(branch->then_branch)->expression;
                if(call&&call->kind==syntax::ExprKind::Call&&call->facts&&call->facts->entity==f) {
                    std::cout<<" actualCall=";location(call->location);
                }
            }
            std::cout<<std::endl;
        }
    };
    print(nullptr,p.graph.root_demands);
    for(const auto* f:roles)print(f,f->demands);
}
void controls(Parsed& p,const sema::FunctionEntity* other, bool same_graph=false) {
    auto first=p.observe();report(p.is_provider?"provider":"caller",first);
    require(first.observed(),"actual runtime demand closure refused");
    auto definitions=p.definitions;
    p.definitions.pop_back();require(!p.observe().observed(),"missing definition accepted");
    p.definitions=definitions;p.definitions.push_back(definitions[0]);
    require(!p.observe().observed(),"extra definition accepted");p.definitions=definitions;
    auto* node=p.graph.root_demands;require(node,"actual root demand missing");
    const auto saved=*node;
    node->function=const_cast<sema::FunctionEntity*>(other);
    require(!p.observe().observed(),same_graph?"unexpected real caller function accepted":"foreign real function accepted");*node=saved;
    node->function=nullptr;require(!p.observe().observed(),"missing function accepted");*node=saved;
    node->call=false;require(!p.observe().observed(),"noncall accepted");*node=saved;
    node->next=node;require(!p.observe().observed(),"cycle accepted");*node=saved;
    auto restored=p.observe();report("restored",restored);
    require(restored.observed()&&restored.root_demands==first.root_demands&&
        restored.member_demands==first.member_demands&&restored.distinct_demands==first.distinct_demands,
        "actual observation not restored");
}
void caller_trap_controls(Parsed& p) {
    require(!p.is_provider,"caller-only trap controls");
    auto* active=const_cast<sema::FunctionEntity*>(p.caller.reads[0].getter);
    auto* boolean=const_cast<sema::FunctionEntity*>(p.caller.reads[0].boolean_getter);
    auto* trap=active->demands;
    auto* root=p.graph.root_demands;
    require(trap&&trap->function&&trap->function->builtin==sema::BuiltinFunction::Trap&&
        root&&!boolean->demands,"actual selected trap demand roles");
    auto first=p.observe();require(first.observed()&&first.guard_trap_edges==2,"actual caller trap edges");
    const auto saved_root=*root;const auto saved_trap=*trap;
    root->function=trap->function;
    require(!p.observe().observed(),"root trap accepted");*root=saved_root;

    // Move the actual selected active getter's node to the actual bool
    // getter instead: same builtin identity is not a generic permission.
    active->demands=nullptr;boolean->demands=trap;
    require(!p.observe().observed(),"bool getter trap accepted");
    boolean->demands=nullptr;active->demands=trap;

    trap->call=false;require(!p.observe().observed(),"noncall getter trap accepted");*trap=saved_trap;
    trap->function=root->function;require(!p.observe().observed(),"wrong getter demand accepted");*trap=saved_trap;
    active->demands=nullptr;require(!p.observe().observed(),"missing getter trap accepted");active->demands=trap;
    const auto* branch=static_cast<const syntax::IfStmt*>(active->body->body->items[0]);
    auto* call=static_cast<const syntax::ExpressionStmt*>(branch->then_branch)->expression;
    require(call&&call->facts&&call->facts->entity==trap->function,"actual direct getter call identity");
    // Analyzer::new_facts allocates a mutable ExprFacts arena record;
    // the AST only exposes a const view (Analyzer::facts_of does this
    // same cast). Restore the actual record immediately in this test.
    auto* facts=const_cast<sema::ExprFacts*>(call->facts);
    const auto* original=facts->entity;
    facts->entity=root->function;
    require(!p.observe().observed(),"wrong direct getter call identity accepted");facts->entity=original;
    const auto restored=p.observe();report("trap-restored",restored);
    require(restored.observed()&&restored.guard_trap_edges==first.guard_trap_edges&&
        restored.root_demands==first.root_demands&&restored.member_demands==first.member_demands&&
        restored.distinct_demands==first.distinct_demands,"trap restoration");
}
}
int main(int argc,char** argv) {
    if(argc!=5&&(argc!=6||(std::string(argv[5])!="caller-telemetry"&&std::string(argv[5])!="caller-only")))return 2;
    try {
        if(argc==6) {
            Parsed caller(argv[2],argv[3],argv[4],false);
            if(std::string(argv[5])=="caller-telemetry") {
                auto r=caller.observe();report("caller",r);
                caller_telemetry(caller);
                return r.observed()?0:1;
            }
            controls(caller,caller.definitions.at(0),true);
            caller_trap_controls(caller);
            std::cout<<"NATIVE_GROUPED_EXPECTED_RUNTIME_CALLER_UNIT_PASS twelve controls, prior actual provider retained\n";
            return 0;
        }
        Parsed provider(argv[1],argv[3],argv[4],true);
        Parsed caller(argv[2],argv[3],argv[4],false);
        controls(provider,caller.definitions.at(0));controls(caller,provider.definitions.at(0));
        std::cout<<"NATIVE_GROUPED_EXPECTED_RUNTIME_DEMAND_UNIT_PASS two live source roles twelve controls\n";
    } catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}

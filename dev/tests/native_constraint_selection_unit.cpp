// SPDX-License-Identifier: Apache-2.0
#include "sema/analyzer.h"
#include "sema/function_records.h"
#include "sema/template_records.h"
#include "syntax/syntax_unit.h"
#include "lex/language_mode.h"
#include <cassert>
#include <cstring>
#include <iostream>

int main(int argc,char** argv) {
    assert(argc==2);
    PreprocessorOptions options;options.cxx_edition=23;options.strict=true;
    options.literals=ReadLanguageMode("c++23").literals;
    syntax::SyntaxUnit unit(options,argv[1]);assert(unit.parse());
    sema::SemanticGraph graph(options.plain_char_unsigned,options.target);
    sema::Analyzer analyzer(graph,unit.identifiers(),sema::AnalysisMode::Semantics);
    analyzer.set_source_language(options);analyzer.set_number_dialect(options.literals);
    analyzer.set_cxx_edition(options.cxx_edition,options.diagnose_cxx_extensions());
    analyzer.set_source_positions(&unit.positions());analyzer.analyze(unit.tree());
    auto find=[&](const char* name) {
        const auto* id=unit.identifiers().intern(name,std::strlen(name));
        auto result=graph.names.qualified(graph.global,id,sema::LookupFilter::Ordinary);
        assert(result.found()&&!result.ambiguous);
        return result.binding;
    };
    auto called=[&](const char* name) {
        const auto* f=static_cast<const sema::FunctionEntity*>(find(name)->entity);
        assert(f->body && f->body->body && f->body->body->items.size==1);
        const auto* s=f->body->body->items[0];assert(s->kind==syntax::StmtKind::Return);
        const auto* e=static_cast<const syntax::ValueStmt*>(s)->value;
        assert(e && e->kind==syntax::ExprKind::Call && e->facts && (e->facts->flags&sema::kDirectCall));
        const auto* selected=static_cast<const sema::FunctionEntity*>(e->facts->entity);
        assert(selected && selected->primary && selected->defined && selected->body!=selected->primary->body);
        return selected;
    };
    const auto* wide=called("wide");
    const auto* small=called("small");
    assert(wide==called("repeated") && wide!=small && wide->primary!=small->primary);
    const auto* integer=graph.types.fundamental(FundamentalType::Int);
    const auto* boolean=graph.types.fundamental(FundamentalType::Bool);
    assert(sema::ArgumentsOf(wide)[0]==integer && sema::ArgumentsOf(small)[0]==boolean);
    for(const auto* f:{wide,small}) {
        assert(f->instantiated && f->instantiation==sema::FactState::Done &&
               f->constraint_satisfaction_proved && f->constraint_predicate &&
               f->constraint_predicate->head==sema::HeadOf(f->primary));
        assert(f->constraint_predicate->normalization_state==sema::FactState::Done &&
               f->constraint_predicate->normalized);
    }
    const auto* explicit_=called("explicit_instance");
    assert(explicit_->explicit_specialization && !explicit_->instantiated &&
           sema::ArgumentsOf(explicit_)[0]==integer && !explicit_->constraint_predicate);
    auto class_of=[&](const char* name) {
        const auto* t=find(name)->type->canonical;
        assert(t->kind==sema::TypeKind::Class);
        const auto* cls=static_cast<const sema::ClassEntity*>(t->entity);
        assert(cls->templ);return cls;
    };
    const auto* primary=class_of("Primary");
    const auto* pointer=class_of("Pointer");
    const auto* constant=class_of("ConstPointer");
    const auto* explicit_class=class_of("Explicit");
    assert(primary->templ->partial==nullptr && pointer->templ->partial!=nullptr &&
           constant->templ->partial!=nullptr && pointer->templ->partial!=constant->templ->partial);
    assert(explicit_class->templ->explicit_specialization);
    assert(find("PrimaryType")->type->canonical==boolean);
    assert(find("PointerType")->type->canonical==integer);
    assert(find("ConstPointerType")->type->canonical==graph.types.fundamental(FundamentalType::UnsignedInt));
    assert(find("ExplicitType")->type->canonical==graph.types.fundamental(FundamentalType::LongInt));
    assert(graph.constraint_predicate_requests==graph.constraint_predicate_hits+graph.constraint_predicate_evaluations);
    assert(graph.constraint_predicate_hits>0 && graph.constraint_predicate_evaluations>0);
    assert(graph.constraint_normalization_requests==graph.constraint_normalization_hits+graph.constraint_normalization_builds);
    assert(graph.constraint_subsumption_requests==graph.constraint_subsumption_hits+graph.constraint_subsumption_evaluations);
    assert(graph.constraint_subsumption_evaluations>0 && graph.partial_selections==2 && graph.partial_candidates>=3);
    std::cout<<"Actual CXCfronted satisfied typed selected overload, explicit and class partial specialization identities PASS "
             <<"predicate_evals="<<graph.constraint_predicate_evaluations<<" hits="<<graph.constraint_predicate_hits
             <<" normalized="<<graph.constraint_normalization_builds<<" subsumption="<<graph.constraint_subsumption_evaluations
             <<" partial_candidates="<<graph.partial_candidates<<" partial_selected="<<graph.partial_selections<<"\n";
}

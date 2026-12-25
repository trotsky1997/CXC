// SPDX-License-Identifier: Apache-2.0
#include "sema/analyzer.h"
#include "sema/entity_records.h"
#include "sema/template_records.h"
#include "sema/function_records.h"
#include "syntax/syntax_unit.h"
#include "lex/language_mode.h"
#include <cassert>
#include <cstring>
#include <iostream>

int main(int argc,char** argv) {
    assert(argc==2);
    PreprocessorOptions options;
    options.cxx_edition=23;options.strict=true;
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
    const auto* integer=graph.types.fundamental(FundamentalType::Int);
    const auto* unsignedint=graph.types.fundamental(FundamentalType::UnsignedInt);
    const auto* boolean=graph.types.fundamental(FundamentalType::Bool);
    const auto* a=find("A")->type->canonical;
    const auto* b=find("B")->type->canonical;
    const auto* c=find("C")->type->canonical;
    // Same type arguments through a default and typedef have one entity;
    // a different argument cannot reuse that class identity.
    assert(a==b && a!=c && a->kind==sema::TypeKind::Class && c->kind==sema::TypeKind::Class);
    auto* ca=static_cast<const sema::ClassEntity*>(a->entity);
    auto* cc=static_cast<const sema::ClassEntity*>(c->entity);
    assert(ca!=cc && ca->templ && cc->templ && ca->templ->pattern==cc->templ->pattern);
    assert(ca->templ->argument_count==1 && cc->templ->argument_count==1);
    assert(ca->templ->arguments[0]==integer && cc->templ->arguments[0]==unsignedint);
    assert(ca->templ->definition_state==sema::FactState::Done && cc->templ->definition_state==sema::FactState::Done);
    assert(find("IA")->type->canonical==integer && find("IC")->type->canonical==unsignedint);

    // Inspect the true bound call, not a second deduction pass or a
    // reconstruction from its printed name. Every instance body is the
    // concrete analyzed copy with its own scope, not the template pattern.
    auto called=[&](const char* name) {
        const auto* entity=static_cast<const sema::FunctionEntity*>(find(name)->entity);
        assert(entity && entity->body && entity->body->body && entity->body->body->items.size==1);
        const auto* s=entity->body->body->items[0];
        assert(s->kind==syntax::StmtKind::Return);
        const auto* value=static_cast<const syntax::ValueStmt*>(s)->value;
        assert(value && value->kind==syntax::ExprKind::Call && value->facts &&
               (value->facts->flags&sema::kDirectCall));
        const auto* selected=static_cast<const sema::FunctionEntity*>(value->facts->entity);
        assert(selected && selected->primary && selected->primary->templated && selected->instantiated &&
               selected->defined && !selected->explicit_specialization && selected->scope &&
               selected->instantiation==sema::FactState::Done &&
               selected->body && selected->body!=selected->primary->body &&
               selected->body->body && selected->body->body->items.size==1);
        return selected;
    };
    const auto* first=called("first");
    const auto* again=called("again");
    const auto* flags=called("flags");
    assert(first==again && first!=flags && first->primary==flags->primary);
    assert(sema::ArgumentsOf(first)[0]==integer && sema::ArgumentsOf(flags)[0]==boolean);
    const auto* body=static_cast<const syntax::ValueStmt*>(first->body->body->items[0])->value;
    assert(body && body->facts && body->facts->entity && body->facts->entity->kind==sema::EntityKind::Parameter &&
           body->facts->type->canonical==integer);
    const auto* number=called("number");
    assert(number==called("number_again") && number->primary!=first->primary);
    const auto* argument=sema::ArgumentsOf(number)[0];
    assert(argument->kind==sema::TypeKind::Value && argument->element==integer && argument->bound==9);
    assert(graph.function_template_requests==graph.function_template_hits+graph.function_template_entities);
    assert(graph.function_template_hits>=2 && graph.function_template_entities==3);
    assert(graph.class_template_requests==graph.class_template_hits+graph.class_template_entities);
    assert(graph.class_template_hits>=1 && graph.class_template_entities>=2);
    assert(graph.instantiated_classes>=2 && graph.instantiated_functions==3 && graph.template_depth_peak>=1);
    assert(graph.function_body_requests>=graph.instantiated_functions && graph.class_body_requests>=graph.instantiated_classes);
    std::cout<<"Actual CXCfronted template key and typed body entity reuse: function_requests="
             <<graph.function_template_requests<<" hits="<<graph.function_template_hits<<" entities="<<graph.function_template_entities
             <<" class_requests="<<graph.class_template_requests<<" hits="<<graph.class_template_hits
             <<" entities="<<graph.class_template_entities<<" function_bodies="<<graph.instantiated_functions
             <<" class_bodies="<<graph.instantiated_classes<<" depth="<<graph.template_depth_peak<<" PASS\n";
}

// SPDX-License-Identifier: Apache-2.0
#include "sema/analyzer.h"
#include "sema/constant_values.h"
#include "sema/entity_records.h"
#include "syntax/syntax_unit.h"
#include "lex/language_mode.h"
#include <cassert>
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
    const auto& ds=unit.tree().declarations;assert(ds.size==4);
    auto function=[&](unsigned i) {
        assert(ds[i]->kind==syntax::DeclKind::Function);
        const auto* f=static_cast<const syntax::FunctionDecl*>(ds[i]);
        assert(f->declared && f->body.body);
        return f;
    };
    auto returned=[&](const syntax::FunctionDecl* f,unsigned i) {
        const auto* s=f->body.body->items[i];
        assert(s->kind==syntax::StmtKind::Return);
        return static_cast<const syntax::ValueStmt*>(s)->value;
    };
    const auto* integer=graph.types.fundamental(FundamentalType::Int);
    const auto* main=function(3);assert(main->body.body->items.size==5);
    const uint64_t values[]={4,9,11,42};
    for(unsigned i=0;i<4;++i) {
        const auto* statement=main->body.body->items[i];assert(statement->kind==syntax::StmtKind::Declaration);
        const auto* d=static_cast<const syntax::DeclarationStmt*>(statement)->declaration;
        assert(d && d->kind==syntax::DeclKind::Simple);
        const auto& v=static_cast<const syntax::SimpleDecl*>(d)->declarators[0];
        const auto* entity=static_cast<const sema::VariableEntity*>(v.declared->entity);
        assert(entity->is_constexpr && entity->constant==sema::ConstantState::Value &&
               entity->value.type->canonical==integer && entity->value.bits==values[i]);
        const auto* expression=v.initializer->expression;
        assert(expression && expression->facts);
        if(i!=3) {
            assert(expression->kind==syntax::ExprKind::Call);
            const auto* proof=graph.constant_call_proof(expression);
            assert(proof && proof->stable && proof->type==integer && proof->bits==values[i] &&
                   proof->function==expression->facts->entity);
            if(i==2) {
                assert((expression->facts->flags&sema::kImmediateValue) && expression->facts->immediate &&
                       expression->facts->immediate->kind==sema::ValueKind::Integer &&
                       expression->facts->immediate->bits==values[i]);
            }
        } else {
            assert(expression->kind==syntax::ExprKind::Conditional);
            const auto* skipped=static_cast<const syntax::ConditionalExpr*>(expression)->else_expr;
            assert(skipped && skipped->kind==syntax::ExprKind::Call && !graph.constant_call_proof(skipped));
        }
    }
    // The same typed nested call site returns different values in real
    // evaluations. It may be witnessed but never asserted as constant
    // across arbitrary runtime invocations of that definition.
    const auto* nested=graph.constant_call_proof(returned(function(1),0));
    assert(nested && nested->type==integer && !nested->stable &&
           nested->function==function(0)->declared->entity);
    // A real ordinary runtime call has no fabricated constexpr proof.
    assert(!graph.constant_call_proof(returned(main,4)));
    assert(graph.constant_call_proof_sites>=5 && graph.constant_call_proof_observations>=6);
    assert(graph.constant_steps==graph.constant_steps_executed+graph.constant_steps_reused+graph.constant_steps_forced);
    assert(graph.constant_memo_requests==graph.constant_memo_hits+graph.constant_memo_misses);
    std::cout<<"Actual Native scalar constant values/selected invocation, unstable repeated site and skipped/runtime no-witness PASS: observations="
             <<graph.constant_call_proof_observations<<" sites="<<graph.constant_call_proof_sites<<" logical="
             <<graph.constant_steps<<" executed="<<graph.constant_steps_executed<<" replayed="
             <<graph.constant_steps_reused<<" depth="<<graph.constant_call_depth_peak<<"\n";
}

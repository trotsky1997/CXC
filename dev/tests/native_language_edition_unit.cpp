// SPDX-License-Identifier: Apache-2.0
#include "sema/analyzer.h"
#include "syntax/syntax_unit.h"
#include "lex/language_mode.h"
#include <cassert>
#include <cstring>
#include <iostream>
int main(int argc,char** argv) {
    assert(argc==2);
    PreprocessorOptions options;
    options.cxx_edition=26;options.strict=true;options.literals=ReadLanguageMode("c++26").literals;
    syntax::SyntaxUnit unit(options,argv[1]);assert(unit.parse());
    sema::SemanticGraph graph(options.plain_char_unsigned,options.target);
    sema::Analyzer analyzer(graph,unit.identifiers(),sema::AnalysisMode::Semantics);
    analyzer.set_source_language(options);analyzer.set_number_dialect(options.literals);
    analyzer.set_cxx_edition(options.cxx_edition,options.diagnose_cxx_extensions());
    analyzer.set_source_positions(&unit.positions());analyzer.analyze(unit.tree());
    const auto& declarations=unit.tree().declarations;assert(declarations.size==3);
    const auto* allowed=static_cast<const syntax::FunctionDecl*>(declarations[0]);
    const auto* removed=static_cast<const syntax::SimpleDecl*>(declarations[1]);
    const auto* main=static_cast<const syntax::FunctionDecl*>(declarations[2]);
    assert(declarations[0]->kind==syntax::DeclKind::Function && declarations[1]->kind==syntax::DeclKind::Simple);
    const auto& d=removed->declarators[0];
    assert(d.initializer && d.initializer->kind==syntax::InitializerKind::Delete && d.initializer->expression);
    assert(d.initializer->expression->kind==syntax::ExprKind::Literal);
    const auto* dead=static_cast<const sema::FunctionEntity*>(d.declared->entity);
    const auto* live=static_cast<const sema::FunctionEntity*>(allowed->declared->entity);
    assert(dead->deleted && dead->deletion_diagnostic &&
           std::strcmp(dead->deletion_diagnostic,"use of a deleted function: choose signed input")==0);
    assert(!live->deleted && live->deletion_diagnostic==nullptr);
    const auto* value=static_cast<const syntax::ValueStmt*>(main->body.body->items[0])->value;
    assert(value->kind==syntax::ExprKind::Call && value->facts && value->facts->entity==live && live!=dead);
    assert(graph.deleted_reason_declarations==1 && graph.deleted_reason_uses==0);
    std::cout<<"Actual typed C++26 reason, deleted vs selected live function identity and counters: PASS\n";
}

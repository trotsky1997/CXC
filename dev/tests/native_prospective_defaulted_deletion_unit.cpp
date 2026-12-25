// SPDX-License-Identifier: Apache-2.0
// Real parsed/instantiated class graph, not synthetic flags or a fake AST.
#include "lex/identifier_table.h"
#include "sema/analyzer.h"
#include "sema/semantic_graph.h"
#include "syntax/syntax_unit.h"

#include <cstring>
#include <iostream>
#include <set>

namespace {
const sema::ClassEntity* alias_class(const sema::SemanticGraph& graph, const char* alias)
{
    for (const sema::Binding* binding=graph.global->bindings; binding!=nullptr; binding=binding->next)
        if (binding->kind==sema::BindingKind::TypeAlias && binding->name!=nullptr &&
            std::strcmp(binding->name->spelling,alias)==0)
            return sema::ClassOf(binding->type);
    return nullptr;
}
bool check(const sema::SemanticGraph& graph, const char* alias, bool selected_defaulted,
           bool selected_deleted, unsigned unselected_defaulted, unsigned unselected_other)
{
    const auto* cls=alias_class(graph,alias);
    if (cls==nullptr || !cls->complete || cls->destructor==nullptr ||
        cls->destructor->defaulted!=selected_defaulted || cls->destructor->deleted!=selected_deleted)
    {
        std::cerr<<alias<<": selected destructor mismatch\n";
        return false;
    }
    std::set<const sema::FunctionEntity*> members;
    for (const sema::Binding* b=cls->scope->bindings; b!=nullptr; b=b->next)
        if (b->kind==sema::BindingKind::Function && b->entity!=nullptr && b->entity->owner==cls->scope)
        {
            const auto* f=static_cast<const sema::FunctionEntity*>(b->entity);
            if (f->destructor)
                members.insert(f);
        }
    if (members.erase(cls->destructor)!=1)
    {
        std::cerr<<alias<<": selected destructor not found in declarations\n";
        return false;
    }
    unsigned defaults=0, others=0;
    for (const auto* f:members)
        if (f->defaulted)
        {
            ++defaults;
            if (!f->deleted) {
                std::cerr<<alias<<": unselected defaulted prospective destructor is not deleted\n";
                return false;
            }
        }
        else
        {
            // A nondefaulted prospective destructor is not implicitly
            // deleted by selection, though one explicitly deleted remains so.
            ++others;
            if (f->deleted != (std::strcmp(alias,"FFalse")==0)) {
                std::cerr<<alias<<": unselected nondefaulted destructor deletion mismatch\n";
                return false;
            }
        }
    if (defaults!=unselected_defaulted || others!=unselected_other)
    {
        std::cerr<<alias<<": unexpected prospective destructor count\n";
        return false;
    }
    return true;
}
}
int main(int argc,char** argv)
{
    if (argc!=2) return 2;
    PreprocessorOptions options;
    options.cxx_edition=20;
    syntax::SyntaxUnit unit(options,argv[1]);
    if (!unit.parse()) { std::cerr<<unit.error()<<'\n'; return 1; }
    sema::SemanticGraph graph(options.plain_char_unsigned,options.target);
    graph.names.reserve(unit.counters().bindings);
    sema::Analyzer analyzer(graph,unit.identifiers(),sema::AnalysisMode::Semantics);
    analyzer.set_source_language(options);
    analyzer.set_cxx_edition(options.cxx_edition,options.diagnose_cxx_extensions());
    analyzer.set_source_positions(&unit.positions());
    try { analyzer.analyze(unit.tree()); }
    catch (const sema::SemanticError& e) { std::cerr<<unit.describe(e.location(),e.what())<<'\n'; return 1; }
    return check(graph,"DFalse",true,false,0,1) &&
           check(graph,"DTrue",false,false,1,0) &&
           check(graph,"RFalse",false,false,1,0) &&
           check(graph,"RTrue",true,false,0,1) &&
           check(graph,"FFalse",true,false,0,1) &&
           check(graph,"FTrue",false,true,1,0) &&
           check(graph,"PlainAlias",true,false,0,0) ? 0 : 1;
}

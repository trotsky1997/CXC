// SPDX-License-Identifier: Apache-2.0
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
bool check(const sema::SemanticGraph& graph, const char* alias, bool default_deleted,
           unsigned others, bool other_deleted)
{
    const auto* cls=alias_class(graph,alias);
    if (cls==nullptr || !cls->complete) {
        std::cerr<<alias<<": class missing or incomplete\n";
        return false;
    }
    std::set<const sema::FunctionEntity*> defaults;
    for (const sema::Binding* b=cls->scope->bindings; b!=nullptr; b=b->next)
        if (b->kind==sema::BindingKind::Function && b->entity!=nullptr && b->entity->owner==cls->scope)
        {
            const auto* f=static_cast<const sema::FunctionEntity*>(b->entity);
            if (!f->constructor || f->implicit || f->templated || f->inherited!=nullptr) continue;
            const auto* type=f->type->canonical;
            bool matches=true;
            for (uint32_t i=0; matches && i<type->param_count; ++i)
                matches=f->default_arguments!=nullptr && f->default_arguments[i]!=nullptr;
            if (matches) defaults.insert(f);
        }
    unsigned found_default=0, found_other=0;
    for (const auto* f:defaults)
        if (f->defaulted) {
            ++found_default;
            if (f->deleted!=default_deleted) {
                std::cerr<<alias<<": defaulted default constructor deleted flag "<<f->deleted
                         <<", expected "<<default_deleted<<'\n';
                return false;
            }
        } else {
            ++found_other;
            if (f->deleted!=other_deleted) {
                std::cerr<<alias<<": nondefaulted default constructor deletion mismatch\n";
                return false;
            }
        }
    if (found_default!=1 || found_other!=others) {
        std::cerr<<alias<<": unexpected constructor count\n";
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
    if (!unit.parse()) {std::cerr<<unit.error()<<'\n';return 1;}
    sema::SemanticGraph graph(options.plain_char_unsigned,options.target);
    graph.names.reserve(unit.counters().bindings);
    sema::Analyzer analyzer(graph,unit.identifiers(),sema::AnalysisMode::Semantics);
    analyzer.set_source_language(options);
    analyzer.set_cxx_edition(options.cxx_edition,options.diagnose_cxx_extensions());
    analyzer.set_source_positions(&unit.positions());
    try {analyzer.analyze(unit.tree());}
    catch(const sema::SemanticError& e){std::cerr<<unit.describe(e.location(),e.what())<<'\n';return 1;}
    return check(graph,"DFalse",false,1,false) &&
           check(graph,"DTrue",true,1,false) &&
           check(graph,"RFalse",true,1,false) &&
           check(graph,"RTrue",false,1,false) &&
           check(graph,"AFalse",false,1,false) &&
           check(graph,"ATrue",true,1,false) &&
           check(graph,"FFalse",false,1,true) &&
           check(graph,"FTrue",true,1,true) &&
           check(graph,"PlainAlias",false,0,false) ? 0:1;
}

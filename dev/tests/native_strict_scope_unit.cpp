// SPDX-License-Identifier: Apache-2.0
#include "sema/analyzer.h"
#include "sema/native_strict_scope.h"
#include "syntax/syntax_unit.h"
#include "lex/language_mode.h"
#include <cassert>
#include <iostream>
#include <string>
#include <vector>

int main(int argc,char** argv) {
    if(argc!=2)return 2;
    struct Case { const char* name; const char* code; uint64_t line; };
    const Case cases[]={{"positive",nullptr,0},{"readonly-local",nullptr,0},
                          {"local-escape","CX2004",4},{"alias-escape","CX2004",5},
                          {"temp-escape","CX2004",3},{"param-escape","CX2004",3},
                          {"unknown-reference","CXN0001",3},{"arithmetic","CXN0001",3},
                          {"external","CXN0001",4},{"recurse","CXN0001",3},
                          {"fallthrough","CXN0001",2},{"spoof-builtin","CXN0001",17},
                          // Initialization is an independent LowIR obligation.
                          {"uninitialized",nullptr,0}};
    for(const auto& c:cases) {
        const auto path=std::string(argv[1])+"/"+c.name+".cpp";
        PreprocessorOptions options;options.cxx_edition=23;options.strict=true;
        options.literals=ReadLanguageMode("c++23").literals;
        syntax::SyntaxUnit unit(options,path);
        if(!unit.parse()){std::cerr<<c.name<<": "<<unit.error()<<'\n';return 1;}
        sema::SemanticGraph graph(options.plain_char_unsigned,options.target);
        graph.names.reserve(unit.counters().bindings);
        sema::Analyzer analyzer(graph,unit.identifiers(),sema::AnalysisMode::Semantics);
        analyzer.set_source_language(options);analyzer.set_number_dialect(options.literals);
        analyzer.set_cxx_edition(options.cxx_edition,options.diagnose_cxx_extensions());
        analyzer.set_source_positions(&unit.positions());
        try { analyzer.analyze(unit.tree()); }
        catch(const sema::SemanticError& e) {std::cerr<<c.name<<": "<<unit.describe(e.location(),e.what())<<'\n';return 1;}
        const auto result=sema::CheckNativeStrictScope(unit.tree(),unit.builtin_begin(),unit.builtin_end());
        bool observed=false;
        for(const auto& finding:result.findings){
            std::cout<<c.name<<" "<<finding.code<<" "<<unit.positions().line_of(finding.location)
                     <<" "<<finding.message<<"\n";
            if(c.code && finding.code==c.code && unit.positions().line_of(finding.location)==c.line) observed=true;
        }
        assert(result.functions>0 && result.statements>0 && result.returns>0);
        if(c.code)assert(observed);
        else assert(result.findings.empty());
        if(std::string(c.name)=="readonly-local")assert(result.reference_bindings==1);
        std::cout<<c.name<<" functions="<<result.functions<<" statements="<<result.statements
                 <<" expressions="<<result.expressions<<" refs="<<result.reference_bindings<<" PASS\n";
    }
}

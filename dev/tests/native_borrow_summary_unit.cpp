// SPDX-License-Identifier: Apache-2.0
#include "sema/analyzer.h"
#include "sema/native_strict_scope.h"
#include "sema/native_strict_summary.h"
#include "syntax/syntax_unit.h"
#include "lex/language_mode.h"
#include <iostream>
#include <stdexcept>
#include <string>
namespace {
void require(bool b,const char* message){if(!b)throw std::runtime_error(message);}
struct Case {
    const char* name;
    const char* diagnostic;
    unsigned line;
    size_t summaries=0,parameters=0,arguments=0,forwarded=0,reads=0;
};
void test(const char* root,const Case& c) {
    PreprocessorOptions o;o.strict=true;o.cxx_edition=23;o.literals=ReadLanguageMode("c++23").literals;
    syntax::SyntaxUnit u(o,std::string(root)+"/"+c.name+".cpp");
    require(u.parse(),c.name);
    sema::SemanticGraph g(o.plain_char_unsigned,o.target);
    sema::Analyzer a(g,u.identifiers(),sema::AnalysisMode::Semantics);
    a.set_source_language(o);a.set_number_dialect(o.literals);
    a.set_cxx_edition(o.cxx_edition,o.diagnose_cxx_extensions());a.set_source_positions(&u.positions());
    a.analyze(u.tree());
    const sema::NativeStrictSummarySet group;
    const auto result=sema::CheckNativeStrictScope(u.tree(),u.builtin_begin(),u.builtin_end(),g,o.cxx_edition,a,&group);
    if(c.diagnostic) {
        bool found=false;
        for(const auto& f:result.findings) {
            const auto line=f.location==UINT32_MAX?0:u.positions().line_of(f.location);
            std::cout<<c.name<<" "<<f.code<<" "<<line<<" "<<f.message<<'\n';
            if(f.code==c.diagnostic && line==c.line)found=true;
        }
        require(found,c.name);
    } else {
        if(!result.findings.empty())for(const auto& f:result.findings)std::cerr<<c.name<<" "<<f.message<<'\n';
        require(result.findings.empty(),c.name);
        require(result.borrow_summary_functions==c.summaries &&
                result.borrow_parameter_checks==c.parameters && result.borrow_argument_checks==c.arguments &&
                result.borrow_forward_checks==c.forwarded && result.borrow_read_checks==c.reads,c.name);
        require(result.runtime_edges.size()==c.arguments,c.name);
        for(const auto& edge:result.runtime_edges)
            require(edge.caller && edge.callee && edge.location!=UINT32_MAX,c.name);
    }
    std::cout<<c.name<<" PASS\n";
}
}
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    try {
        size_t passed=0;
        for(const Case& c:{
            Case{"direct",nullptr,0,1,1,1,0,1},Case{"forward",nullptr,0,2,2,2,1,1},
            Case{"repeated",nullptr,0,1,1,2,0,1},Case{"mixed",nullptr,0,2,2,2,0,2},
            Case{"temporary","CXN0001",2},Case{"mutable-owner","CXN0001",4},
            Case{"self-init","CXN0001",3},Case{"mutable-parameter","CXN0001",1},
            Case{"local-escape","CX2004",3},Case{"parameter-return","CXN0001",2},
            Case{"recursive","CXN0001",2},Case{"external","CXN0001",4},
            Case{"address-escape","CXN0001",2}}){test(argv[1],c);++passed;}
        std::cout<<"NATIVE_BORROW_SUMMARY_UNIT_PASS cases="<<passed<<'\n';
    } catch(const std::exception& e){std::cerr<<e.what()<<" FAILED\n";return 1;}
}

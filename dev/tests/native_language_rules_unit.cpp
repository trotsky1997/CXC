// SPDX-License-Identifier: Apache-2.0
#include "sema/analyzer.h"
#include "sema/native_strict_scope.h"
#include "syntax/syntax_unit.h"
#include "lex/language_mode.h"
#include <iostream>
#include <stdexcept>
#include <string>
namespace {
void require(bool v,const char* msg){if(!v)throw std::runtime_error(msg);}
struct Case {
    const char* name;
    const char* code=nullptr;
    unsigned line=0;
    size_t shared=0,exclusive=0,ends=0,arithmetic=0;
};
void test(const char* root,const Case& c){
    PreprocessorOptions o;o.strict=true;o.cxx_edition=23;o.literals=ReadLanguageMode("c++23").literals;
    syntax::SyntaxUnit u(o,std::string(root)+"/"+c.name+".cpp");
    require(u.parse(),c.name);
    sema::SemanticGraph g(o.plain_char_unsigned,o.target);
    sema::Analyzer a(g,u.identifiers(),sema::AnalysisMode::Semantics);
    a.set_source_language(o);a.set_number_dialect(o.literals);
    a.set_cxx_edition(o.cxx_edition,o.diagnose_cxx_extensions());a.set_source_positions(&u.positions());
    a.analyze(u.tree());
    const auto report=sema::CheckNativeStrictScope(u.tree(),u.builtin_begin(),u.builtin_end(),g,o.cxx_edition,a);
    if(c.code) {
        bool found=false;
        for(const auto& f:report.findings) {
            const auto line=f.location==UINT32_MAX?0:u.positions().line_of(f.location);
            std::cout<<c.name<<" "<<f.code<<" "<<line<<" "<<f.message<<'\n';
            if(f.code==c.code && line==c.line)found=true;
        }
        require(found,c.name);
    } else {
        for(const auto& f:report.findings)std::cerr<<c.name<<" "<<f.code<<" "<<f.message<<'\n';
        require(report.findings.empty(),c.name);
        require(report.shared_loan_checks==c.shared && report.exclusive_loan_checks==c.exclusive &&
                report.lexical_loan_ends==c.ends && report.arithmetic_functions.size()==c.arithmetic &&
                report.mutable_references.size()==c.exclusive && report.integer_candidates.size()==c.arithmetic,c.name);
        for(const auto& ref:report.mutable_references)require(ref.function && ref.reference && ref.owner && ref.reference!=ref.owner,c.name);
        for(const auto& candidate:report.integer_candidates)require(candidate.function && candidate.expression,c.name);
    }
    std::cout<<c.name<<" PASS\n";
}
}
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    try {
        size_t passed=0;
        for(const Case& c:{
            Case{"exclusive-release",nullptr,0,0,1,1,0},Case{"shared-release",nullptr,0,2,0,2,0},
            Case{"sequential-exclusive",nullptr,0,0,2,2,0},
            Case{"guarded-add",nullptr,0,0,0,0,1},Case{"local-divide",nullptr,0,0,0,0,1},
            Case{"unsigned-add",nullptr,0,0,0,0,1},Case{"local-shift",nullptr,0,0,0,0,1},
            Case{"local-negate",nullptr,0,0,0,0,1},Case{"constant-divisor",nullptr,0,0,0,0,1},
            Case{"exclusive-overlap","CX2001",4},Case{"shared-exclusive","CX2001",4},
            Case{"shared-mutation","CX2008",4},Case{"exclusive-owner-read","CX2001",4},
            Case{"exclusive-owner-write","CX2001",4},Case{"uninitialized-owner","CXN0001",3},
            Case{"raw-pointer","CX1003",2},Case{"literal-div-zero","CX3004",2},
            Case{"literal-shift","CX3006",2},Case{"literal-overflow","CX3009",2},
            // Candidate source typing is not a physical arithmetic proof;
            // these distinct source bodies pass only that source stage.
            Case{"local-zero",nullptr,0,0,0,0,1},Case{"unknown-div",nullptr,0,0,0,0,1},
            Case{"unknown-shift",nullptr,0,0,0,0,1},Case{"unknown-add",nullptr,0,0,0,0,1},
            Case{"unknown-negate",nullptr,0,0,0,0,1},Case{"unknown-rem",nullptr,0,0,0,0,1},
            Case{"unknown-rshift",nullptr,0,0,0,0,1},Case{"unknown-multiply",nullptr,0,0,0,0,1},Case{"signed-min-div",nullptr,0,0,0,0,1},
            Case{"local-invalid-shift",nullptr,0,0,0,0,1},Case{"local-overflow",nullptr,0,0,0,0,1}
        }){test(argv[1],c);++passed;}
        std::cout<<"NATIVE_LANGUAGE_RULES_UNIT_PASS cases="<<passed<<'\n';
    } catch(const std::exception& e){std::cerr<<e.what()<<" FAILED\n";return 1;}
}

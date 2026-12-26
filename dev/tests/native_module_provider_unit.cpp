// SPDX-License-Identifier: Apache-2.0
#include "sema/analyzer.h"
#include "sema/native_module_provider.h"
#include "sema/native_strict_scope.h"
#include "syntax/syntax_unit.h"
#include "syntax/module_intent_document.h"
#include "lex/language_mode.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
unsigned passed=0;
void require(bool value,const char* message) {
    if(!value)throw std::runtime_error(message);
}
void pass(std::string_view name) {++passed;std::cout<<name<<" PASS\n";}
std::string name(const sema::FunctionEntity* f) {
    return f && f->name?std::string(f->name->spelling,f->name->length):std::string{};
}
struct Case {
    const char* file;
    const char* message;
    unsigned line;
    bool syntax_only=false;
};
void test(const char* root,const Case& c) {
    const auto path=std::string(root)+"/"+c.file+".cppm";
    PreprocessorOptions options;options.cxx_edition=23;options.strict=true;
    options.literals=ReadLanguageMode("c++23").literals;
    syntax::SyntaxUnit unit(options,path);
    syntax::ModuleIntentDocument document;
    const bool parsed=unit.parse_module_provider(document,"lane.editor");
    if(c.syntax_only) {
        require(!parsed && unit.error().find(c.message)!=std::string::npos,c.file);
        pass(c.file);return;
    }
    if(!parsed)std::cerr<<unit.error()<<'\n';
    require(parsed,c.file);
    sema::SemanticGraph graph(options.plain_char_unsigned,options.target);
    graph.names.reserve(unit.counters().bindings);
    sema::Analyzer analyzer(graph,unit.identifiers(),sema::AnalysisMode::Semantics);
    analyzer.set_source_language(options);analyzer.set_number_dialect(options.literals);
    analyzer.set_cxx_edition(options.cxx_edition,options.diagnose_cxx_extensions());
    analyzer.set_source_positions(&unit.positions());
    analyzer.analyze(unit.tree());
    const auto strict=sema::CheckNativeStrictScope(unit.tree(),unit.builtin_begin(),
        unit.builtin_end(),graph,options.cxx_edition,analyzer);
    const auto result=sema::CheckNativeModuleProvider(document,unit.tree(),graph,strict,
        unit.builtin_begin(),unit.builtin_end());
    if(c.message) {
        bool found=false;
        for(const auto& finding:result.findings) {
            std::cout<<c.file<<" "<<unit.describe(finding.location,finding.message.c_str())<<'\n';
            found=found || (finding.message.find(c.message)!=std::string::npos &&
                unit.positions().line_of(finding.location)==c.line);
        }
        require(!result.accepted() && result.exports.empty() && result.private_functions.empty() && found,c.file);
        pass(c.file);return;
    }
    require(result.accepted() && strict.findings.empty(),c.file);
    if(std::string_view(c.file)=="valid") {
        using Type=sema::NativeModuleScalar;
        require(result.module=="lane.editor" && result.exports.size()==4 &&
            result.private_functions.size()==2 && result.declarations_checked==6 &&
            result.signature_checks==11 && result.has_private_fragment &&
            result.private_fragment_definitions==1,"actual provider record counts");
        const char* names[]={"module_answer","module_flag","module_count","module_sink"};
        const Type results[]={Type::I32,Type::Bool,Type::U32,Type::Void};
        for(size_t i=0;i<4;++i) {
            const auto& e=result.exports[i];
            require(e.name==names[i] && e.symbol==e.name && name(e.entity)==e.name &&
                e.entity->c_linkage && !e.entity->internal_linkage && e.is_noexcept &&
                e.result==results[i] && e.parameters.size()==(i==3?0:1) &&
                (i==3 || e.parameters[0]==results[i]) &&
                std::find(strict.checked_functions.begin(),strict.checked_functions.end(),e.entity)!=strict.checked_functions.end(),
                "actual exported typed entity/signature");
        }
        require(unit.positions().line_of(result.exports[0].location)==3 &&
            unit.positions().column_of(result.exports[0].location)==23 &&
            name(result.private_functions[0])=="helper" && name(result.private_functions[1])=="hidden" &&
            result.private_functions[0]->internal_linkage && result.private_functions[1]->internal_linkage,
            "actual source location and private identities");
        // Controlled in-memory negative: exact real typed AST is held fixed;
        // an invalid shuffled origin map must not yield any export record.
        auto shuffled=document;
        std::swap(shuffled.declarations[0],shuffled.declarations[1]);
        auto bad=sema::CheckNativeModuleProvider(shuffled,unit.tree(),graph,strict,
            unit.builtin_begin(),unit.builtin_end());
        require(!bad.accepted() && bad.exports.empty() &&
            bad.findings.front().message.find("actual origin")!=std::string::npos,
            "shuffled actual origin rejected");
        pass("shuffled-origin");
        auto incomplete=strict;
        incomplete.checked_functions.erase(std::find(incomplete.checked_functions.begin(),incomplete.checked_functions.end(),
            result.exports[0].entity));
        bad=sema::CheckNativeModuleProvider(document,unit.tree(),graph,incomplete,
            unit.builtin_begin(),unit.builtin_end());
        require(!bad.accepted() && bad.exports.empty() && !bad.findings.empty() &&
            bad.findings.front().message.find("Strict body identity")!=std::string::npos,
            "missing actual source proof rejected");
        pass("missing-typed-source-proof");
    }
    if(std::string_view(c.file)=="uninitialized")
        require(result.exports.size()==1,"source identity alone is not CFG proof");
    if(std::string_view(c.file)=="unknown-arithmetic")
        require(result.exports.size()==1 && strict.arithmetic_functions.size()==1 && strict.integer_candidates.size()==1,
                "source identity admits only candidate, not physical arithmetic proof");
    pass(c.file);
}
}
int main(int argc,char** argv)
{
    if(argc!=2)return 2;
    try {
        for(const Case& c:{
            Case{"valid",nullptr,0},Case{"non-c-export","explicit C linkage",2},
            Case{"static-export","internal linkage",2},
            Case{"nonstatic-private","explicit internal static linkage",2},
            Case{"private-type","explicit static scalar function definition",2},
            Case{"pointer-signature","parameter exceeds fixed scalar ABI coverage",2},
            Case{"duplicate-name","duplicate Native module provider function name",3},
            Case{"inline-export","concrete noninline typed function body",2},
            Case{"default-argument","parameter exceeds fixed scalar ABI coverage",2},
            Case{"redeclaration","explicit C-linkage scalar function definition",2},
            Case{"unknown-arithmetic",nullptr,0},
            Case{"uninitialized",nullptr,0},
            Case{"unsupported-import","does not support imports",2,true},
            Case{"private-export","export requires module interface purview",4,true}
        })test(argv[1],c);
        std::cout<<"NATIVE_MODULE_PROVIDER_UNIT_PASS cases="<<passed<<'\n';
    } catch(const sema::SemanticError& e) {
        std::cerr<<"unexpected semantic rejection: "<<e.what()<<'\n';return 1;
    } catch(const std::exception& e) {
        std::cerr<<e.what()<<" FAILED\n";return 1;
    }
}

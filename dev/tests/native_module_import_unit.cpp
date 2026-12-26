// SPDX-License-Identifier: Apache-2.0
#include "driver/native_module_bmi.h"
#include "lex/language_mode.h"
#include "sema/analyzer.h"
#include "sema/native_module_import.h"
#include "sema/native_module_provider.h"
#include "sema/native_strict_scope.h"
#include "syntax/module_intent_document.h"
#include "syntax/syntax_unit.h"

#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
unsigned passed=0;
void require(bool b,const char* m) {if(!b)throw std::runtime_error(m);}
void pass(const char* name) {++passed;std::cout<<name<<" PASS\n";}
PreprocessorOptions options() {
    PreprocessorOptions o;o.cxx_edition=23;o.literals=ReadLanguageMode("c++23").literals;return o;
}
void configure(sema::Analyzer& a,const PreprocessorOptions& o,syntax::SyntaxUnit& u) {
    a.set_source_language(o);a.set_number_dialect(o.literals);
    a.set_cxx_edition(o.cxx_edition,o.diagnose_cxx_extensions());
    a.set_source_positions(&u.positions());
}
driver::NativeModuleBmi provider(const std::string& path) {
    auto o=options();o.strict=true;
    syntax::SyntaxUnit u(o,path);syntax::ModuleIntentDocument doc;
    require(u.parse_module_provider(doc,"lane.editor"),"actual provider parse");
    sema::SemanticGraph g(o.plain_char_unsigned,o.target);
    sema::Analyzer a(g,u.identifiers(),sema::AnalysisMode::Semantics);configure(a,o,u);
    a.analyze(u.tree());
    const auto strict=sema::CheckNativeStrictScope(u.tree(),u.builtin_begin(),u.builtin_end(),g,o.cxx_edition,a);
    const auto p=sema::CheckNativeModuleProvider(doc,u.tree(),g,strict,u.builtin_begin(),u.builtin_end());
    require(p.accepted() && p.exports.size()==4 && p.private_functions.size()==2,"actual provider records");
    driver::NativeModuleBmi b;b.module=p.module;b.edition=o.cxx_edition;
    b.typed_declarations=p.declarations_checked;b.private_functions=p.private_functions.size();
    for(const auto& e:p.exports) {
        driver::NativeModuleBmiRecord r;r.name=e.name;r.symbol=e.symbol;r.file=u.positions().file_of(e.location);
        r.line=u.positions().line_of(e.location);r.column=u.positions().column_of(e.location);
        r.result=static_cast<uint8_t>(e.result);r.is_noexcept=e.is_noexcept;
        for(auto param:e.parameters)r.parameters.push_back(static_cast<uint8_t>(param));
        b.exports.push_back(std::move(r));
    }
    std::vector<uint8_t> image;driver::NativeModuleBmiWork w;std::string error;
    require(driver::encode_native_module_bmi(b,image,w,error),"actual typed BMI serialization");
    driver::NativeModuleBmi loaded;
    require(driver::decode_native_module_bmi(image,loaded,w,error) && loaded==b,"actual typed BMI decoding");
    return loaded;
}
void test(const std::string& directory,const driver::NativeModuleBmi& bmi,const char* name,bool good) {
    auto o=options();syntax::SyntaxUnit u(o,directory+"/"+name+".cpp");syntax::ModuleIntentDocument doc;
    if(!u.parse_module_importer(doc)) {
        std::cerr<<u.error()<<'\n';require(!good,name);pass(name);return;
    }
    require(doc.imports.size()==1 && doc.imports[0].name==bmi.module,"actual import intent");
    sema::SemanticGraph g(o.plain_char_unsigned,o.target);
    sema::Analyzer a(g,u.identifiers(),sema::AnalysisMode::Semantics);configure(a,o,u);
    std::vector<sema::NativeModuleImportSpec> specs;
    for(const auto& r:bmi.exports)specs.push_back({&r,doc.imports[0].location});
    std::vector<sema::NativeModuleImportBinding> bindings;
    std::vector<sema::NativeModuleImportCall> calls;
    try {a.analyze(u.tree(),&specs,&bindings,&calls);}
    catch(const sema::SemanticError& e) {
        std::cout<<name<<" "<<u.describe(e.location(),e.what())<<'\n';
        require(!good,name);pass(name);return;
    }
    const auto result=sema::CheckNativeModuleImport(bindings,calls,g,o.cxx_edition);
    if(!good) {
        require(!result.accepted() && result.imported_symbols.empty() && !result.findings.empty(),name);
        for(const auto& f:result.findings)std::cout<<name<<" "<<u.describe(f.location,f.message.c_str())<<'\n';
        pass(name);return;
    }
    if(!result.accepted())for(const auto& f:result.findings)std::cerr<<u.describe(f.location,f.message.c_str())<<'\n';
    require(result.accepted() && result.typed_bindings==4 && result.visible_binding_checks==4 &&
        result.typed_signature_checks==7,name);
    if(std::string(name)=="local-shadow") {
        require(result.imported_calls==0 && result.imported_symbols.empty(),"lexical shadow must not become imported use");
        pass(name);return;
    }
    require(result.imported_calls==4 && result.imported_symbols==std::vector<std::string>{
        "module_sink","module_flag","module_count","module_answer"},"selected real imported call entities");
    // Controlled unit negatives hold the real graph and actual AST fixed.
    // They are never written to an executable or used to execute imported code.
    auto changed=bmi.exports[0];changed.result=3;
    auto invalid=bindings;invalid[0].record=&changed;
    auto bad=sema::CheckNativeModuleImport(invalid,calls,g,o.cxx_edition);
    require(!bad.accepted() && bad.imported_symbols.empty(),"typed result mismatch rejected");
    pass("typed-result-mismatch");
    changed=bmi.exports[0];changed.parameters[0]=3;
    bad=sema::CheckNativeModuleImport(invalid,calls,g,o.cxx_edition);
    require(!bad.accepted() && bad.imported_symbols.empty(),"typed parameter mismatch rejected");
    pass("typed-parameter-mismatch");
    invalid=bindings;invalid.push_back(bindings[0]);
    bad=sema::CheckNativeModuleImport(invalid,calls,g,o.cxx_edition);
    require(!bad.accepted() && bad.imported_symbols.empty(),"duplicate typed identity rejected");
    pass("duplicate-typed-identity");
    auto wrong_call=calls;wrong_call[0].facts=calls.back().facts;
    bad=sema::CheckNativeModuleImport(bindings,wrong_call,g,o.cxx_edition);
    require(!bad.accepted() && bad.imported_symbols.empty(),"wrong call fact identity rejected");
    pass("wrong-selected-call-fact");
    pass(name);
}
}
int main(int argc,char** argv) {
    if(argc!=3)return 2;
    try {
        const auto bmi=provider(argv[1]);
        test(argv[2],bmi,"valid",true);test(argv[2],bmi,"local-shadow",true);
        for(const auto* name:{"private-name","private-helper","wrong-arity","wrong-argument",
                              "redeclare","redefine","overload","address","late-import","late-import-prefix"})
            test(argv[2],bmi,name,false);
        std::cout<<"NATIVE_MODULE_IMPORT_UNIT_PASS cases="<<passed<<'\n';
    } catch(const std::exception& e) {std::cerr<<e.what()<<" FAILED\n";return 1;}
}

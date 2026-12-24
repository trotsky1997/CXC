// SPDX-License-Identifier: Apache-2.0
#include "syntax/module_probe.h"
#include "syntax/parser.h"
#include "driver/interpret_module_report.h"
#include "preprocess/preprocessor.h"
#include <cstdlib>
#include <sstream>

namespace {
template<class T> void require(const T& value) {if(!static_cast<bool>(value))std::abort();}
driver::InterpretModuleIssue parse(const std::string& source) {
    std::istringstream input(source);
    PreprocessorOptions options;options.cxx_edition=23;options.strict=true;
    Preprocessor preprocessor(options,"module-test.cpp",&input);
    PostTokenizer post(preprocessor,&preprocessor.identifiers(),options.literals,options.target,false,23);
    post.defer_imaginary_values();post.set_source_positions(preprocessor,false,false);
    Arena spellings,arena;
    syntax::ParseTokenStream tokens(post,spellings,false);
    tokens.set_prelude(preprocessor.builtin_begin(),preprocessor.builtin_end());
    syntax::Parser parser(tokens,preprocessor.identifiers(),arena,false,true,true,false,false,true,false);
    parser.set_source_positions(preprocessor);
    driver::InterpretModuleCapture capture;
    try {require(parser.parse_translation_unit()!=nullptr);}
    catch(const syntax::UnsupportedNativeModule& error) {
        const auto& syntax=error.syntax();
        driver::InterpretModuleIssue issue;
        issue.present=true;issue.kind=syntax.kind;issue.name=syntax.name;issue.exported=syntax.exported;
        issue.file=preprocessor.file_of(syntax.location);
        issue.line=preprocessor.line_of(syntax.location);issue.column=preprocessor.column_of(syntax.location);
        driver::record_interpret_module_issue(std::move(issue));
    }
    return capture.issue;
}
void actual_module_grammar_and_source_mapping() {
    auto interface=parse("export module sample.math;\nexport int answer();\n");
    require(interface.present && interface.kind=="module-interface" && interface.name=="sample.math" && interface.exported);
    require(interface.file=="module-test.cpp" && interface.line==1 && interface.column==1);
    auto implementation=parse("module sample.math;\nint answer(){return 42;}\n");
    require(implementation.kind=="module-implementation" && !implementation.exported);
    auto partition=parse("export module sample.math:detail;\n");
    require(partition.kind=="module-partition" && partition.name=="sample.math:detail");
    require(parse("module;\n").kind=="global-module-fragment");
    require(parse("module : private;\n").kind=="private-module-fragment");
    require(parse("import :detail;\n").kind=="partition-import");
    auto imported=parse("#line 71 \"owned-input.cpp\"\nimport std;\n");
    require(imported.kind=="standard-library-import" && imported.name=="std");
    require(imported.file=="owned-input.cpp" && imported.line==71 && imported.column==1);
    require(parse("export import std.compat;\n").exported);
    require(parse("import <vector>;\n").kind=="header-unit-import");
    require(parse("import \"local.hpp\";\n").name=="\"local.hpp\"");
    require(parse("export { int answer(); }\n").kind=="export-block");
}
void preprocessing_and_ordinary_identifiers_are_preserved() {
    require(!parse("// import std;\nconst char* text=\"export module x;\";\nint main(){return 42;}\n").present);
    require(!parse("#if 0\nimport std;\nexport module absent;\n#endif\nint main(){return 42;}\n").present);
    require(!parse("int import(int n){return n;} int main(){int module=42;return import(module);}\n").present);
    require(!parse("struct module {}; module object; int main(){return 42;}\n").present);
    auto expanded=parse("#define LIBRARY std\nimport LIBRARY;\n");
    require(expanded.kind=="standard-library-import" && expanded.name=="std" && expanded.line==2);
}
void capture_is_owned_and_scoped() {
    require(driver::interpret_module_sink()==nullptr);
    driver::InterpretModuleCapture outer;
    {driver::InterpretModuleCapture inner;
        auto issue=parse("import std;\n");
        driver::record_interpret_module_issue(issue);
        require(inner.issue.present && inner.issue.name=="std" && !outer.issue.present);
    }
    auto issue=parse("import local.math;\n");
    driver::record_interpret_module_issue(std::move(issue));
    require(outer.issue.name=="local.math" && outer.issue.file=="module-test.cpp");
}
}
int main() {
    actual_module_grammar_and_source_mapping();preprocessing_and_ordinary_identifiers_are_preserved();capture_is_owned_and_scoped();
}

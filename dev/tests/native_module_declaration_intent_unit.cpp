// SPDX-License-Identifier: Apache-2.0
#include "syntax/module_intent_document.h"
#include "syntax/parser.h"
#include "preprocess/preprocessor.h"
#include "lex/identifier_table.h"
#include <cstdlib>
#include <sstream>
#include <string>

namespace {
void require(bool value) { if (!value) std::abort(); }
template<class Visit> void parse(const std::string& source, Visit visit) {
    std::istringstream input(source);
    PreprocessorOptions options; options.cxx_edition=23; options.strict=true;
    Preprocessor pp(options,"association.cpp",&input);
    PostTokenizer post(pp,&pp.identifiers(),options.literals,options.target,false,23);
    post.defer_imaginary_values(); post.set_source_positions(pp,false,false);
    Arena spellings, arena;
    syntax::ParseTokenStream tokens(post,spellings,false);
    syntax::Parser parser(tokens,pp.identifiers(),arena,false,true,true,false,false,true,false);
    parser.set_source_positions(pp);
    visit(parser,pp);
}
std::string name(const syntax::ModuleDeclarationIntent& entry) {
    require(entry.declaration && entry.declaration->kind==syntax::DeclKind::Function);
    const auto* f=static_cast<const syntax::FunctionDecl*>(entry.declaration);
    const auto* id=f->declarator->name->last().identifier;
    return {id->spelling,id->length};
}
const std::string source =
    "export module api.demo;\nimport other.api;\nexport import std;\n"
    "#if 0\nexport int decoy(){return 7;}\n#endif\n"
    "export int foo(int x){return x;}\n"
    "export { double foo(double x){return x;} int bar(){return 0;} }\n"
    "int internal(){return 1;}\n";
}
int main() {
    parse(source,[](auto& parser,auto& pp){
        syntax::ModuleIntentDocument doc;
        require(parser.parse_module_intent_document(doc));
        require(doc.introducer.name=="api.demo" && doc.introducer.kind=="module-interface");
        require(doc.imports.size()==2 && doc.imports[0].name=="other.api" && !doc.imports[0].exported);
        require(doc.imports[1].name=="std" && doc.imports[1].exported);
        require(doc.declarations.size()==4);
        require(name(doc.declarations[0])=="foo" && name(doc.declarations[1])=="foo");
        require(doc.declarations[0].declaration!=doc.declarations[1].declaration);
        require(name(doc.declarations[2])=="bar" && name(doc.declarations[3])=="internal");
        require(doc.declarations[0].form==syntax::WrittenExportForm::Direct);
        require(doc.declarations[1].form==syntax::WrittenExportForm::Block);
        require(doc.declarations[2].form==syntax::WrittenExportForm::Block);
        require(doc.declarations[3].form==syntax::WrittenExportForm::None);
        require(pp.line_of(doc.declarations[0].export_location)==7);
        require(pp.line_of(doc.declarations[1].export_location)==8);
        require(doc.declarations[1].export_location==doc.declarations[2].export_location);
    });
    parse(source,[](auto& parser,auto&){
        bool rejected=false;
        try { parser.parse_translation_unit(); }
        catch (const syntax::UnsupportedNativeModule&) { rejected=true; }
        require(rejected);
    });
    for(const std::string bad: {
        "export module api.demo; export int broken(;",
        "export module api.demo; export { int ok(){return 1;}",
        "export module api.demo; module : private; module : private;",
        "export module api.demo:part; module : private;",
        "export module api.demo; import <vector;"
    }) {
        parse(bad,[](auto& parser,auto&){
            syntax::ModuleIntentDocument doc;
            require(!parser.parse_module_intent_document(doc));
            require(doc.declarations.empty() && doc.imports.empty() && doc.introducer.name.empty());
        });
    }
}

// SPDX-License-Identifier: Apache-2.0
#include "syntax/module_declaration_origins.h"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <utility>
namespace {
void require(bool value) { if(!value) std::abort(); }
std::string write(const std::filesystem::path& dir,const std::string& name,const std::string& body) {
    auto path=dir/name;
    std::ofstream out(path); out<<body; require(out.good());
    return path.string();
}
}
int main(int argc,char** argv) {
    require(argc==2);
    std::filesystem::path dir=argv[1];
    auto a=write(dir,"origin-a.cppm",
        "export module api.a; export import api.b; "
        "export int same(int n){return n;} "
        "export { double same(double n){return n;} } "
        "int internal(){return 1;} "
        "namespace space { int nested(){return 2;} }");
    auto b=write(dir,"origin-b.cppm",
        "export module api.b; export int same(int n){return n;} int internal(){return 3;}");
    PreprocessorOptions options; options.cxx_edition=23; options.strict=true;
    syntax::ModuleSourceGraph graph;
    std::string error;
    require(syntax::inspect_module_source_graph(options,{{"api.a",a},{"api.b",b}},"api.a",graph,error));
    syntax::ModuleDeclarationOrigins origins;
    require(origins.assign(std::move(graph)) && origins.declaration_count()==6);
    const auto& a_doc=*origins.document(0);
    const auto& b_doc=*origins.document(1);
    require(*origins.source_path(0)==a && *origins.source_path(1)==b);
    require(a_doc.introducer.name=="api.a" && b_doc.introducer.name=="api.b");
    auto a_first=origins.find(a_doc.declarations[0].declaration);
    auto a_second=origins.find(a_doc.declarations[1].declaration);
    auto a_internal=origins.find(a_doc.declarations[2].declaration);
    auto b_first=origins.find(b_doc.declarations[0].declaration);
    auto b_internal=origins.find(b_doc.declarations[1].declaration);
    require(a_first && a_first->source_unit==0 && a_first->written_export==syntax::WrittenExportForm::Direct);
    require(a_second && a_second->source_unit==0 && a_second->written_export==syntax::WrittenExportForm::Block);
    require(a_internal && a_internal->source_unit==0 && a_internal->written_export==syntax::WrittenExportForm::None);
    require(b_first && b_first->source_unit==1 && b_first->written_export==syntax::WrittenExportForm::Direct);
    require(b_internal && b_internal->source_unit==1 && b_internal->written_export==syntax::WrittenExportForm::None);
    // The source graph's re-export does not copy another unit's AST owner or
    // turn its written internal declarations into export intent.
    require(a_doc.declarations[0].declaration!=b_doc.declarations[0].declaration);
    require(a_doc.declarations[3].declaration->kind==syntax::DeclKind::Namespace);
    auto ns=static_cast<const syntax::NamespaceDecl*>(a_doc.declarations[3].declaration);
    require(origins.find(ns) && ns->declarations.size==1);
    require(!origins.find(ns->declarations[0])); // unsupported nested origin, not guessed
    require(!origins.find(nullptr) && !origins.document(2) && !origins.source_path(2));

    syntax::ModuleSourceGraph invalid;
    require(syntax::inspect_module_source_graph(options,{{"api.a",a},{"api.b",b}},"api.a",invalid,error));
    invalid.nodes[1]->document.declarations.push_back(invalid.nodes[0]->document.declarations[0]);
    require(!origins.assign(std::move(invalid)) && origins.declaration_count()==0);
    require(!origins.document(0)); // reject ambiguous duplicated AST ownership
}

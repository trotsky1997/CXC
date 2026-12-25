// SPDX-License-Identifier: Apache-2.0
#include "syntax/module_export_constraint.h"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <utility>

namespace {
void require(bool value) { if(!value) std::abort(); }
}
int main(int argc,char** argv) {
    require(argc==2);
    const auto path=std::filesystem::path(argv[1])/"constraints.cppm";
    {
        std::ofstream out(path);
        out<<"export module api.constraints;\n"
           <<"export static int bad_function(){return 0;}\n"
           <<"export static int bad_variable;\n"
           <<"export { static int bad_prototype(int); }\n"
           <<"export namespace { int hidden; }\n"
           <<"export int candidate(){return 1;}\n"
           <<"static int internal(){return 2;}\n"
           <<"export int repeated(int);\n"
           <<"int repeated(int x){return x;}\n"
           <<"export namespace named { int possible; }\n"
           <<"export const int const_candidate=1;\n";
        require(out.good());
    }
    PreprocessorOptions options; options.cxx_edition=23; options.strict=true;
    syntax::ModuleSourceGraph graph; std::string error;
    require(syntax::inspect_module_source_graph(options,{{"api.constraints",path.string()}},"api.constraints",graph,error));
    syntax::ModuleDeclarationOrigins origins;
    require(origins.assign(std::move(graph)));
    const auto* document=origins.document(0);
    require(document && document->declarations.size()==10);
    using Constraint=syntax::ModuleExportConstraint;
    const auto check=[&](size_t i) {
        return syntax::check_written_module_export(origins,document->declarations[i].declaration);
    };
    require(check(0).constraint==Constraint::RejectExplicitStaticName);
    require(check(1).constraint==Constraint::RejectExplicitStaticName);
    require(check(2).constraint==Constraint::RejectExplicitStaticName);
    require(check(3).constraint==Constraint::RejectExplicitUnnamedNamespace);
    for(size_t i=4;i<10;++i)
        require(check(i).constraint==Constraint::RequiresSemanticResolution);
    require(check(0).location!=0 && check(3).location!=0);
    const auto* named=static_cast<const syntax::NamespaceDecl*>(document->declarations[8].declaration);
    require(named->declarations.size==1);
    require(syntax::check_written_module_export(origins,named->declarations[0]).constraint==Constraint::UnknownOrigin);
    require(syntax::check_written_module_export(origins,nullptr).constraint==Constraint::UnknownOrigin);
    syntax::SyntaxUnit ordinary(options,path.string());
    require(!ordinary.parse() && ordinary.unsupported_module());
}

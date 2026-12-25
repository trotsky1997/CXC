// SPDX-License-Identifier: Apache-2.0
#include "syntax/module_source_graph.h"
#include <cstdlib>
#include <filesystem>
#include <fstream>
namespace {
void require(bool value) { if (!value) std::abort(); }
std::string write(const std::filesystem::path& directory,const std::string& file,const std::string& source) {
    auto path=directory/file;
    std::ofstream out(path); out<<source; require(out.good());
    return path.string();
}
}
int main(int argc,char** argv) {
    require(argc==2);
    const std::filesystem::path dir=argv[1];
    auto root=write(dir,"root.cppm","export module api.root; import api.a; export import api.b; export int root(){return 0;}");
    auto a=write(dir,"a.cppm","export module api.a; import api.b; export int a(){return 1;}");
    auto b=write(dir,"b.cppm","export module api.b; export int b(){return 2;}");
    PreprocessorOptions options; options.cxx_edition=23; options.strict=true;
    syntax::ModuleSourceGraph graph;
    std::string error;
    const std::vector<syntax::ModuleSourceCandidate> good{{"api.root",root},{"api.a",a},{"api.b",b}};
    require(syntax::inspect_module_source_graph(options,good,"api.root",graph,error));
    require(error.empty() && graph.nodes.size()==3);
    require(graph.nodes[0]->document.introducer.name=="api.root");
    require(graph.nodes[0]->source_edges==std::vector<size_t>{1,2});
    require(graph.nodes[1]->source_edges==std::vector<size_t>{2});
    require(graph.nodes[0]->document.imports[1].exported); // written intent only
    require(graph.nodes[2]->document.declarations.size()==1);
    require(graph.nodes[2]->document.declarations[0].declaration->kind==syntax::DeclKind::Function);
    auto reject=[&](const auto& candidates,const std::string& name,const std::string& expected){
        require(!syntax::inspect_module_source_graph(options,candidates,name,graph,error));
        require(graph.nodes.empty() && error.find(expected)!=std::string::npos);
    };
    reject(std::vector<syntax::ModuleSourceCandidate>{{"api.root",root},{"api.a",a}},"api.root","no explicit");
    reject(std::vector<syntax::ModuleSourceCandidate>{{"api.root",root},{"api.a",a},{"api.b",a}},"api.root","differs from parsed");
    auto duplicate=good; duplicate.push_back({"api.a",b});
    reject(duplicate,"api.root","duplicate");
    auto cycle=write(dir,"cyclic.cppm","export module api.b; import api.root;");
    reject(std::vector<syntax::ModuleSourceCandidate>{{"api.root",root},{"api.a",a},{"api.b",cycle}},"api.root","cyclic");
    auto malformed=write(dir,"malformed.cppm","export module api.b; export int broken(;");
    reject(std::vector<syntax::ModuleSourceCandidate>{{"api.root",root},{"api.a",a},{"api.b",malformed}},"api.root","module inspection syntax");
    auto rejected_mode=options; rejected_mode.hosted=true;
    require(!syntax::inspect_module_source_graph(rejected_mode,good,"api.root",graph,error));
    require(graph.nodes.empty() && error.find("non-hosted")!=std::string::npos);
    syntax::SyntaxUnit ordinary(options,root);
    require(!ordinary.parse() && ordinary.unsupported_module());
}

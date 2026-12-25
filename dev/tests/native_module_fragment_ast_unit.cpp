// SPDX-License-Identifier: Apache-2.0
#include "syntax/module_intent_printer.h"
#include "syntax/parser.h"
#include "preprocess/preprocessor.h"
#include <cassert>
#include <sstream>
using namespace syntax;
std::string fixture_path;
template<class F> void parse(const std::string& code,bool expected,F visit){
    std::istringstream text(code);
    PreprocessorOptions options;options.cxx_edition=23;options.strict=true;options.include_paths.push_back(fixture_path);
    Preprocessor pp(options,"fragment.cppm",&text);
    PostTokenizer post(pp,&pp.identifiers(),options.literals,options.target,false,23);
    post.defer_imaginary_values();post.set_source_positions(pp,false,false);
    Arena spellings,arena;
    ParseTokenStream tokens(post,spellings,false);
    Parser parser(tokens,pp.identifiers(),arena,false,true,true,false,false,true,false);parser.set_source_positions(pp);
    ModuleIntentDocument doc;bool parsed=false;
    try {parsed=parser.parse_module_intent_document(doc,false);}
    catch(const ParseError&) {assert(!expected);}
    assert(parsed==expected);
    if(expected)visit(doc);else assert(doc.declarations.empty()&&doc.imports.empty()&&doc.introducer.name.empty());
}
int main(int argc,char** argv){
    assert(argc==2);fixture_path=argv[1];
    parse("module;\n#include \"global.hpp\"\nexport module demo [[vendor::mark]];\nimport <support>;\nexport import helper;\nexport namespace outer::inline v2 { int api; }\nmodule : private;\nimport detail;\nint hidden;\n",true,[](const auto& d){
        assert(d.has_global_fragment&&d.has_private_fragment&&d.introducer.name=="demo");
        assert(d.introducer.attributes.size()==1&&d.introducer.attributes[0][2]=="vendor");
        assert(d.imports.size()==3&&d.imports[0].kind=="header-unit-import"&&d.imports[1].exported);
        assert(d.imports[2].fragment==WrittenModuleFragment::Private);
        assert(d.declarations.size()==3&&d.declarations[0].fragment==WrittenModuleFragment::Global);
        assert(d.declarations[1].form==WrittenExportForm::Direct&&d.declarations[2].fragment==WrittenModuleFragment::Private);
        const auto* outer=static_cast<const NamespaceDecl*>(d.declarations[1].declaration);
        const auto* inner=static_cast<const NamespaceDecl*>(outer->declarations[0]);
        assert(!outer->is_inline&&inner->is_inline);
        std::ostringstream out;PrintModuleIntentDocument(d,out);
        auto text=out.str();assert(text.find("global-module-fragment")<text.find("module-interface demo"));
        assert(text.find("private-module-fragment")>text.find("namespace-definition v2"));
    });
    parse("export module demo:api;\nexport import :part;\nexport int f();\n",true,[](const auto& d){
        assert(d.introducer.kind=="module-partition"&&d.introducer.exported);
        assert(d.imports[0].written_name==":part"&&d.imports[0].name=="demo:part");
    });
    parse("module demo;\nint f();\n",true,[](const auto& d){assert(d.introducer.kind=="module-implementation");});
    parse("import first;\nint middle;\nimport second;\n",true,[](const auto& d){
        assert(d.order.size()==3);
        assert(d.order[0].import&&d.order[0].index==0);
        assert(!d.order[1].import&&d.order[1].index==0);
        assert(d.order[2].import&&d.order[2].index==1);
        std::ostringstream output;PrintModuleIntentDocument(d,output);
        auto text=output.str();
        assert(text.find("module-import first")<text.find("identifier middle"));
        assert(text.find("identifier middle")<text.find("module-import second"));
    });
    for(const auto* bad:{"module demo;\nexport int x;\n","module demo;\nexport import dep;\n",
                         "import dep;\nexport {int x;}\n","export module demo;\nimport <>;\n"})
        parse(bad,false,[](const auto&){});
    std::string bounded="export module budget;\n";
    for(std::size_t n=0;n<kModuleAstEntryBudget;++n)bounded+="import dep;\n";
    parse(bounded,true,[](const auto& d){assert(d.order.size()==kModuleAstEntryBudget&&d.imports.size()==kModuleAstEntryBudget);});
    parse(bounded+"import excess;\n",false,[](const auto&){});
    parse("export module "+std::string(4096,'x')+";\n",true,[](const auto& d){assert(d.introducer.name.size()==4096);});
    parse("export module "+std::string(4097,'x')+";\n",false,[](const auto&){});

    for(const auto* bad:{"module;\nint x;\n","export module demo:part;\nmodule : private;\n","export module demo;\nint x;\nimport late;\n","export module demo;\nmodule : private;\nexport int x;\n","export module demo;\nmodule : private [[x]];\n","export module demo;\nimport <bad;\n"})
        parse(bad,false,[](const auto&){});
}

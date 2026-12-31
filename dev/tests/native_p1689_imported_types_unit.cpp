// SPDX-License-Identifier: Apache-2.0
#include "syntax/module_intent_document.h"
#include "syntax/parser.h"
#include "preprocess/preprocessor.h"
#include <cassert>
#include <sstream>

void check(const std::string& source,bool valid,std::size_t count,const char* name="example") {
    std::istringstream input(source);PreprocessorOptions options;options.cxx_edition=23;options.strict=true;
    Preprocessor pp(options,"unit.cpp",&input);
    PostTokenizer post(pp,&pp.identifiers(),options.literals,options.target,false,23);
    post.defer_imaginary_values();post.set_source_positions(pp,false,false);
    Arena spellings,arena;
    syntax::ParseTokenStream tokens(post,spellings,false);
    syntax::Parser parser(tokens,pp.identifiers(),arena,false,true,true,false,false,true,false);
    parser.set_source_positions(pp);syntax::ModuleIntentDocument doc;
    assert(parser.parse_module_intent_document(doc,true)==valid);
    if(valid)assert(doc.imports.size()==count && doc.introducer.name==name);
}
int main() {
    check("export module example;\nimport other;\nexport Foreign make(){return Foreign{42};}\n",true,1);
    check("export module example;\nimport other;\nForeign f;\nmodule : private;\nimport detail;\nOther value;\n",true,2);
    check("module example;\nForeign f;\n",true,0);
    check("export module example;\nimport other;\nForeign f;\nimport late;\n",false,0);
    check("export module example;\nimport other;\nForeign f(;",false,0);
    check("import first;\nvoid use(Foreign& value) { value.run(); }\n"
          "import second;\nOther next(Foreign);\n",true,2,"");
    check("import example;\nnamespace local { void call(Imported&); }\n",true,1,"");
    check("import first;\nUnknown f(;\n",false,0);
    bool rejected_export=false;
    try {
        check("import first;\nUnknown x;\nexport import second;\n",false,0);
    } catch(const syntax::ParseError& error) {
        rejected_export=std::string(error.what())=="import or export is outside the permitted module prefix";
    }
    assert(rejected_export);
    check("import first;\nUnknown x;\nimport :partition;\n",false,0);
    check("import first;\nUnknown x;\nmodule : private;\n",false,0);
}

// SPDX-License-Identifier: Apache-2.0
#include "syntax/module_probe.h"
#include "syntax/parser.h"
#include "preprocess/preprocessor.h"
#include <cstdlib>
#include <sstream>
#include <string>

namespace {
void require(bool value) { if (!value) std::abort(); }
void check(const std::string& source, const std::string& kind,
           const std::string& name, uint32_t count, bool complete) {
    std::istringstream input(source);
    PreprocessorOptions options; options.cxx_edition=23; options.strict=true;
    Preprocessor preprocessor(options,"intent.cpp",&input);
    PostTokenizer post(preprocessor,&preprocessor.identifiers(),options.literals,options.target,false,23);
    post.defer_imaginary_values(); post.set_source_positions(preprocessor,false,false);
    Arena spellings, arena;
    syntax::ParseTokenStream tokens(post,spellings,false);
    tokens.set_prelude(preprocessor.builtin_begin(),preprocessor.builtin_end());
    syntax::Parser parser(tokens,preprocessor.identifiers(),arena,false,true,true,false,false,true,false);
    parser.set_source_positions(preprocessor);
    bool blocked=false;
    try { parser.parse_translation_unit(); }
    catch(const syntax::UnsupportedNativeModule& e) {
        blocked=true;
        auto ordinal=tokens.absolute_position();
        auto intent=syntax::inspect_native_module_intent(tokens);
        require(intent.has_value());
        require(tokens.absolute_position()==ordinal);
        require(intent->kind==kind && intent->name==name);
        require(intent->recognized_tokens==count && intent->complete_introducer==complete);
        require(intent->kind==e.syntax().kind && intent->name==e.syntax().name);
        require(intent->location==e.syntax().location && intent->exported==e.syntax().exported);
    }
    require(blocked); // No successful module parse or API publication.
}
}
int main() {
    check("export module sample.math;\n","module-interface","sample.math",6,true);
    check("export import sample.math;\n","module-import","sample.math",6,true);
    check("export module sample [[vendor::tag]];\n","module-interface","sample",11,true);
    check("import :part [[vendor::tag]];\n","partition-import",":part",11,true);
    check("module;\n","global-module-fragment","",2,true);
    check("module : private;\n","private-module-fragment",":private",4,true);
    check("import :detail;\n","partition-import",":detail",4,true);
    check("export int f(int);\n","export-declaration","",1,false);
    check("export { int f(int); }\n","export-block","",2,false);
    check("#if 0\nexport module absent;\n#endif\nexport module present;\n",
          "module-interface","present",4,true);
}

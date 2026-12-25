// SPDX-License-Identifier: Apache-2.0
#include "syntax/parser.h"
#include "syntax/ast_printer.h"
#include "preprocess/preprocessor.h"
#include <cassert>
#include <sstream>
using namespace syntax;
static void test(const char* source,bool valid) {
    std::istringstream input(source);PreprocessorOptions opts;opts.cxx_edition=23;opts.strict=true;
    Preprocessor pp(opts,"unit.cpp",&input);
    PostTokenizer post(pp,&pp.identifiers(),opts.literals,opts.target,false,23);
    post.set_source_positions(pp,false,false);
    Arena spellings, arena; ParseTokenStream tokens(post,spellings,false);
    Parser parser(tokens,pp.identifiers(),arena,false,true,true,false,false,true,false);
    parser.set_source_positions(pp);
    const auto* root=parser.parse_translation_unit();
    assert((root != nullptr)==valid);
    if(valid) {std::ostringstream out;PrintTranslationUnit(*root,out);assert(out.str().find("trailing-return-type")!=std::string::npos);}
}
int main() {
 test("struct S { auto f() const volatile & noexcept -> int; };",true);
 test("struct S { void f() noexcept const; };",false);
 test("struct S { void f() const const; };",false);
 test("struct S { void f() noexcept noexcept; };",false);
 test("struct S { auto f()->int noexcept; };",false);
}

// SPDX-License-Identifier: Apache-2.0
#include "syntax/parser.h"
#include "preprocess/preprocessor.h"
#include "lex/identifier_table.h"
#include <cassert>
#include <sstream>
#include <string>

using namespace syntax;
template<class Visitor>
void parse(const std::string& source, unsigned edition, Visitor visit)
{
    std::istringstream in(source);
    PreprocessorOptions options;
    options.cxx_edition=edition; options.strict=true;
    Preprocessor pp(options,"statement-structure.cpp",&in);
    PostTokenizer post(pp,&pp.identifiers(),options.literals,options.target,false,edition);
    post.defer_imaginary_values(); post.set_source_positions(pp,false,false);
    Arena spellings, arena;
    ParseTokenStream tokens(post,spellings,false);
    Parser parser(tokens,pp.identifiers(),arena,false,edition>=14,edition>=17,false,true,edition>=20,false,edition>=23);
    parser.set_source_positions(pp);
    visit(parser,pp);
}
int main()
{
    parse("int f(int x){\n"
          " for(using I=int; x; --x) {}\n"
          " switch(x){case (1,2): break; default: break;}\n"
          " if ! consteval {return x[];} else {return x[1,2];}\n"
          "}\n",23,[](auto& parser,auto& pp){
        auto* tree=parser.parse_translation_unit();
        assert(tree && tree->declarations.size==1 && tree->declarations[0]->kind==DeclKind::Function);
        const auto* f=static_cast<const FunctionDecl*>(tree->declarations[0]);
        const auto& items=f->body.body->items;
        assert(items.size==3 && pp.line_of(items.closing_location)==5);
        assert(items[0]->kind==StmtKind::For && pp.line_of(items[0]->location)==2);
        const auto* loop=static_cast<const ForStmt*>(items[0]);
        assert(loop->init_declaration && loop->init_declaration->kind==DeclKind::Alias);
        const auto* sw=static_cast<const ConditionalLoopStmt*>(items[1]);
        assert(sw->kind==StmtKind::Switch);
        const auto* block=static_cast<const CompoundStmt*>(sw->body);
        const auto* label=static_cast<const CaseStmt*>(block->items[0]);
        assert(label->kind==StmtKind::Case && label->value->kind==ExprKind::Paren);
        assert(pp.line_of(label->location)==3 && pp.column_of(label->location)==12);
        const auto* branch=static_cast<const IfStmt*>(items[2]);
        assert(branch->kind==StmtKind::If && branch->consteval_kind==IfStmt::Consteval::Negated);
        const auto written=[](const Stmt* arm){
            assert(arm->kind==StmtKind::Compound);
            auto* result=static_cast<const CompoundStmt*>(arm)->items[0];
            assert(result->kind==StmtKind::Return);
            auto* value=static_cast<const ValueStmt*>(result)->value;
            assert(value->kind==ExprKind::Subscript);
            return static_cast<const SubscriptExpr*>(value);
        };
        const auto* zero=written(branch->then_branch);
        const auto* two=written(branch->else_branch);
        assert(zero->extended_subscript && zero->index==nullptr && zero->multi_arguments.empty());
        assert(two->extended_subscript && two->multi_arguments.size==2);
        assert(pp.line_of(zero->location)==4 && pp.line_of(two->multi_arguments[1]->location)==4);
    });
    auto reject=[](const std::string& source,unsigned edition,const std::string& diagnostic){
        parse(source,edition,[&](auto& parser,auto& pp){
            bool rejected=false;
            try {rejected=parser.parse_translation_unit()==nullptr;}
            catch(const ParseError& error){
                rejected=true;
                assert(std::string(error.what()).find(diagnostic)!=std::string::npos);
                assert(pp.line_of(error.location())==2);
            }
            assert(rejected);
        });
    };
    reject("void f(){\n for(using I=int; ; ){}\n}",11,"requires C++23");
    reject("void f(){\n if consteval {} else ;\n}",23,"compound else");
    reject("int f(int x){\n switch(x){case 1,2: return 0;}\n}",23,"");
    reject("void f(){\n auto l=[]() noexcept(true,false){};\n}",23,"");
}

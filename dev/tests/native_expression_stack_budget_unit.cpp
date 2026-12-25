// SPDX-License-Identifier: Apache-2.0
#include "syntax/parser.h"
#include "preprocess/preprocessor.h"
#include "lex/identifier_table.h"
#include <cassert>
#include <sstream>
#include <string>

using namespace syntax;
template<class Visitor>
void parsed(const std::string& src, Visitor visitor) {
    std::istringstream input(src);
    PreprocessorOptions opt;opt.cxx_edition=23;opt.strict=true;
    Preprocessor pp(opt,"bounded-expression.cpp",&input);
    PostTokenizer post(pp,&pp.identifiers(),opt.literals,opt.target,false,23);
    post.defer_imaginary_values();post.set_source_positions(pp,false,false);
    Arena tokens_arena,arena;
    ParseTokenStream tokens(post,tokens_arena,false);
    Parser parser(tokens,pp.identifiers(),arena,false,true,true,false,true,true,false,true);
    parser.set_source_positions(pp);
    auto* tree=parser.parse_translation_unit();
    assert(tree && tree->declarations.size==1 && tree->declarations[0]->kind==DeclKind::Function);
    const auto* function=static_cast<const FunctionDecl*>(tree->declarations[0]);
    assert(function->body.body->items.size==1);
    const auto* statement=function->body.body->items[0];
    assert(statement->kind==StmtKind::Expression);
    visitor(static_cast<const ExpressionStmt*>(statement)->expression,parser,pp);
}

int main() {
    constexpr unsigned count=64;
    std::string yields="void f(){\n  ";
    for(unsigned i=0;i<count;++i)yields+="co_yield ";
    yields+="1;\n}\n";
    parsed(yields,[](const Expr* node,auto& parser,auto& pp){
        for(unsigned i=0;i<count;++i) {
            assert(node->kind==ExprKind::Coroutine);
            const auto* operation=static_cast<const CoroutineExpr*>(node);
            assert(operation->operation==TokenKind::KW_CO_YIELD);
            assert(pp.line_of(node->location)==2 && pp.column_of(node->location)==3+i*9);
            node=operation->operand;
        }
        assert(node->kind==ExprKind::Literal);
        if constexpr(telemetry::kEnabled) assert(parser.counters().peak_nesting>=count);
    });
    std::string assigns="void f(int a){\n  ";
    for(unsigned i=0;i<count;++i)assigns+="a=";
    assigns+="1;\n}\n";
    parsed(assigns,[](const Expr* node,auto& parser,auto& pp){
        for(unsigned i=0;i<count;++i) {
            assert(node->kind==ExprKind::Assign);
            const auto* op=static_cast<const BinaryExpr*>(node);
            assert(op->op==TokenKind::OP_ASS && op->left->kind==ExprKind::Id);
            assert(pp.line_of(op->location)==2 && pp.column_of(op->location)==3+i*2);
            node=op->right;
        }
        assert(node->kind==ExprKind::Literal);
        if constexpr(telemetry::kEnabled) assert(parser.counters().peak_nesting>=count);
    });
}

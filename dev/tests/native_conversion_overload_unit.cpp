// SPDX-License-Identifier: Apache-2.0
#include "sema/analyzer.h"
#include "sema/conversions.h"
#include "sema/entity_records.h"
#include "syntax/syntax_unit.h"
#include "lex/language_mode.h"
#include <cassert>
#include <iostream>

int main(int argc, char** argv) {
    assert(argc==2);
    PreprocessorOptions options;
    options.cxx_edition=23;
    options.strict=true;
    options.literals=ReadLanguageMode("c++23").literals;
    syntax::SyntaxUnit unit(options,argv[1]);
    assert(unit.parse());
    sema::SemanticGraph graph(options.plain_char_unsigned,options.target);
    sema::Analyzer analyzer(graph,unit.identifiers(),sema::AnalysisMode::Semantics);
    analyzer.set_source_language(options);
    analyzer.set_number_dialect(options.literals);
    analyzer.set_cxx_edition(options.cxx_edition,options.diagnose_cxx_extensions());
    analyzer.set_source_positions(&unit.positions());
    analyzer.analyze(unit.tree());
    const auto& decls=unit.tree().declarations;
    const auto* integer=graph.types.fundamental(FundamentalType::Int);
    const auto* uint=graph.types.fundamental(FundamentalType::UnsignedInt);
    const auto* boolean=graph.types.fundamental(FundamentalType::Bool);
    const auto* longint=graph.types.fundamental(FundamentalType::LongInt);
    const auto* shortint=graph.types.fundamental(FundamentalType::ShortInt);
    // Direct sequence classification and ordering from real canonical types.
    sema::ConversionRules rules(graph.types);
    using sema::Conversion;
    using sema::ConversionRank;
    using sema::ValueConversion;
    using sema::ValueCategory;
    using sema::LvalueTransform;
    Conversion promotion{}, wider{}, exact{}, flag{}, invalid{};
    assert(rules.implicit({boolean,ValueCategory::PRValue,0},integer,false,promotion));
    assert(promotion.rank==ConversionRank::Promotion &&
           promotion.second==ValueConversion::IntegralPromotion && promotion.result==integer);
    assert(rules.implicit({boolean,ValueCategory::PRValue,0},longint,false,wider));
    assert(wider.rank==ConversionRank::Conversion && rules.compare(promotion,wider)>0 &&
           rules.compare(wider,promotion)<0);
    assert(rules.implicit({integer,ValueCategory::LValue,0},integer,false,exact));
    assert(exact.rank==ConversionRank::Exact && exact.first==LvalueTransform::LvalueToRvalue &&
           exact.second==ValueConversion::None);
    assert(rules.implicit({shortint,ValueCategory::LValue,0},integer,false,promotion));
    assert(promotion.first==LvalueTransform::LvalueToRvalue &&
           promotion.rank==ConversionRank::Promotion);
    assert(rules.implicit({integer,ValueCategory::PRValue,0},boolean,false,flag));
    assert(flag.rank==ConversionRank::Conversion && flag.second==ValueConversion::Boolean);
    assert(!rules.implicit({integer,ValueCategory::PRValue,0},graph.types.pointer(integer),false,invalid));

    // Observe the actual bound call and the winning argument conversion
    // in the analyzed AST; do not select again or infer from spellings.
    assert(decls.size==7);
    auto function=[&](unsigned i) {
        assert(decls[i]->kind==syntax::DeclKind::Function);
        const auto* d=static_cast<const syntax::FunctionDecl*>(decls[i]);
        assert(d->declared && d->declared->entity);
        return d;
    };
    struct Expect { unsigned caller,callee; const sema::Type* parameter;
                    ConversionRank rank; ValueConversion second; };
    const Expect cases[]={{3,0,integer,ConversionRank::Exact,ValueConversion::None},
                          {4,0,integer,ConversionRank::Promotion,ValueConversion::IntegralPromotion},
                          {5,1,uint,ConversionRank::Exact,ValueConversion::None},
                          {6,0,integer,ConversionRank::Exact,ValueConversion::None}};
    const Conversion* observed[4]={};
    unsigned index=0;
    for(const auto& item:cases) {
        const auto* caller=function(item.caller);
        assert(caller->body.body->items.size==1);
        const auto* statement=caller->body.body->items[0];
        assert(statement->kind==syntax::StmtKind::Return);
        const auto* value=static_cast<const syntax::ValueStmt*>(statement)->value;
        assert(value && value->kind==syntax::ExprKind::Call);
        const auto* call=static_cast<const syntax::CallExpr*>(value);
        assert(call->facts && (call->facts->flags&sema::kDirectCall));
        assert(call->facts->entity==function(item.callee)->declared->entity);
        assert(call->arguments.size==1);
        const auto* seq=call->arguments[0]->facts->conversion;
        assert(seq && seq->rank==item.rank && seq->second==item.second &&
               seq->target==item.parameter && seq->result==item.parameter);
        observed[index++]=seq;
    }
    // Same target and first transformation can still mean different
    // sequences; repeated exact selection must return the interned record.
    assert(observed[0]!=observed[1] && observed[0]!=observed[2]);
    assert(observed[0]==observed[3]);
    assert(graph.resolutions==4 && graph.candidates==12);
    assert(graph.overload_candidates==12 && graph.overload_viable==12 &&
           graph.conversion_sequences==12 && graph.overload_comparisons==16 &&
           graph.conversion_rank_comparisons==16);
    assert(graph.conversion_intern_requests==graph.conversion_intern_hits+graph.conversion_intern_records);
    assert(graph.conversion_intern_hits>0 && graph.conversion_intern_probes>=graph.conversion_intern_requests);
    std::cout<<"Actual direct conversion ranks plus 4 selected typed calls; equal interned/unequal classification identity verified; candidates=12 sequences=12 pair comparisons=16 argument comparisons=16 PASS\n";
}

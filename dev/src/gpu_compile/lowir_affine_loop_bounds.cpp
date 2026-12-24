#include "lowir_affine_loop_bounds.hpp"
#include <algorithm>
#include <limits>

namespace cxc::gpu_compile {
std::optional<AffineTripCount> affine_trip_count(std::uint64_t initial,std::uint64_t bound,
    std::int64_t stride,unsigned width,bool signed_comparison,AffineBoundRelation relation) {
    if(!width||width>64||!stride)return {};
    const auto maximum=width==64?UINT64_MAX:(std::uint64_t(1)<<width)-1;
    const auto sign=signed_comparison?(std::uint64_t(1)<<(width-1)):0;
    if(initial>maximum||bound>maximum)return {};
    const auto start=initial^sign,end=bound^sign;
    const bool ascending=relation==AffineBoundRelation::less||relation==AffineBoundRelation::less_equal;
    const bool inclusive=relation==AffineBoundRelation::less_equal||relation==AffineBoundRelation::greater_equal;
    const bool enters=ascending?(inclusive?start<=end:start<end):(inclusive?start>=end:start>end);
    if(!enters)return AffineTripCount{0,initial};
    if((ascending&&stride<0)||(!ascending&&stride>0))return {};
    const auto step=stride>0?static_cast<std::uint64_t>(stride):static_cast<std::uint64_t>(-(stride+1))+1;
    const auto distance=ascending?end-start:start-end;
    auto count=distance/step;
    const bool extra=inclusive||(distance%step!=0);
    if(extra) {
        if(count==UINT64_MAX)return {};
        ++count;
    }
    const auto room=ascending?maximum-start:start;
    if(count>room/step)return {};
    const auto terminal=ascending?start+count*step:start-count*step;
    return AffineTripCount{count,terminal^sign};
}
namespace {
using namespace lowir;
unsigned integer_width(Type type) {
    switch(type.kind()) {
    case TypeKind::I1:return 1;
    case TypeKind::I8:case TypeKind::U8:return 8;
    case TypeKind::I16:case TypeKind::U16:return 16;
    case TypeKind::I32:case TypeKind::U32:return 32;
    case TypeKind::I64:return 64;
    default:return 0;
    }
}
std::optional<std::uint64_t> constant(const FunctionBody& body,const ConstPropResult& facts,Value value) {
    if(value.is(ValueKind::Integer)&&value.index<body.literals.size()) {
        const auto& literal=body.literals[value.index];
        if(!literal.high||literal.high==UINT64_MAX)return literal.low;
    }
    if(value.is(ValueKind::Temp)&&value.index<facts.temps.size()&&facts.temps[value.index].state==ConstState::known)
        return facts.temps[value.index].value;
    return {};
}
bool relation_for(ComparePredicate predicate,bool reversed,bool inverted,
    AffineBoundRelation& relation,bool& signed_comparison) {
    signed_comparison=false;
    switch(predicate) {
    case ComparePredicate::Lt:signed_comparison=true;[[fallthrough]];
    case ComparePredicate::Ult:relation=AffineBoundRelation::less;break;
    case ComparePredicate::Le:signed_comparison=true;[[fallthrough]];
    case ComparePredicate::Ule:relation=AffineBoundRelation::less_equal;break;
    case ComparePredicate::Gt:signed_comparison=true;[[fallthrough]];
    case ComparePredicate::Ugt:relation=AffineBoundRelation::greater;break;
    case ComparePredicate::Ge:signed_comparison=true;[[fallthrough]];
    case ComparePredicate::Uge:relation=AffineBoundRelation::greater_equal;break;
    default:return false;
    }
    auto inverse=[](AffineBoundRelation r,bool inclusive_flip) {
        switch(r) {
        case AffineBoundRelation::less:return inclusive_flip?AffineBoundRelation::greater_equal:AffineBoundRelation::greater;
        case AffineBoundRelation::less_equal:return inclusive_flip?AffineBoundRelation::greater:AffineBoundRelation::greater_equal;
        case AffineBoundRelation::greater:return inclusive_flip?AffineBoundRelation::less_equal:AffineBoundRelation::less;
        case AffineBoundRelation::greater_equal:return inclusive_flip?AffineBoundRelation::less:AffineBoundRelation::less_equal;
        }
        return r;
    };
    if(reversed)relation=inverse(relation,false);
    if(inverted)relation=inverse(relation,true);
    return true;
}
}

std::vector<LowirAffineLoopBound> lowir_affine_loop_bounds(const lowir::FunctionBody& body,
    const LowirCfg& cfg,const LowirLoopForest& forest,
    const std::vector<LowirInductionFact>& induction,const ConstPropResult& constants) {
    using namespace lowir;
    std::vector<LowirAffineLoopBound> rows;
    for(const auto& fact:induction) {
        if(fact.header>=body.blocks.size()||fact.induction>=body.temps.size())continue;
        const auto found=std::find_if(forest.loops.begin(),forest.loops.end(),[&](const auto& loop) {
            return loop.header<cfg.block_ids.size()&&cfg.block_ids[loop.header]==fact.header;
        });
        if(found==forest.loops.end()||found->latches.size()!=1||found->exits.size()!=1||
           found->exits.front().from!=found->header||found->exits.front().to>=cfg.block_ids.size())continue;
        const auto exit=cfg.block_ids[found->exits.front().to];
        const auto branch_id=body.blocks[fact.header].last;
        if(branch_id>=body.instructions.size())continue;
        const auto& branch=body.instructions[branch_id];
        if(branch.op!=Opcode::Branch||!branch.ops[0].is(ValueKind::Temp)||branch.ops[0].index>=body.temps.size()||
           !branch.ops[1].is(ValueKind::Block)||!branch.ops[2].is(ValueKind::Block))continue;
        if((branch.ops[1].index==exit)==(branch.ops[2].index==exit))continue;
        const bool inverted=branch.ops[1].index==exit;
        const auto cmp_id=body.temps[branch.ops[0].index].def;
        if(cmp_id>=body.instructions.size())continue;
        const auto& cmp=body.instructions[cmp_id];
        if(cmp.op!=Opcode::Compare||cmp.flags||cmp.extra_count)continue;
        const auto is_induction=[&](Value x){return x.is(ValueKind::Temp)&&x.index==fact.induction;};
        const bool reversed=is_induction(cmp.ops[1]);
        if(!reversed&&!is_induction(cmp.ops[0]))continue;
        const auto initial=constant(body,constants,fact.initial);
        const auto bound=constant(body,constants,cmp.ops[reversed?0:1]);
        const auto width=integer_width(body.temps[fact.induction].type);
        if(!initial||!bound||!width)continue;
        AffineBoundRelation relation{};
        bool signed_comparison=false;
        if(!relation_for(static_cast<ComparePredicate>(cmp.sub),reversed,inverted,relation,signed_comparison))continue;
        const auto mask=width==64?UINT64_MAX:(std::uint64_t(1)<<width)-1;
        rows.push_back({fact.header,fact.latch,exit,fact.induction,cmp_id,*initial&mask,*bound&mask,
            fact.stride,width,signed_comparison,relation,
            affine_trip_count(*initial&mask,*bound&mask,fact.stride,width,signed_comparison,relation)});
    }
    return rows;
}
}

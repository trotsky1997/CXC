#include "lowir_value_interval.hpp"
#include <algorithm>
namespace cxc::gpu_compile {
namespace {
unsigned width(lowir::Type type){
    using K=lowir::TypeKind;switch(type.kind()){
    case K::I1:return 1;
    case K::I8:case K::U8:return 8;
    case K::I16:case K::U16:return 16;
    case K::I32:case K::U32:return 32;
    case K::I64:return 64;
    default:return 0;
    }
}
std::uint64_t mask(unsigned bits){return bits==64?UINT64_MAX:(std::uint64_t{1}<<bits)-1;}
LowirValueInterval operand(const lowir::FunctionBody& body,lowir::Value value,
    unsigned bits,const std::vector<LowirValueInterval>& facts){
    if(value.is(lowir::ValueKind::Temp)&&value.index<facts.size()&&facts[value.index].width==bits)return facts[value.index];
    if(value.is(lowir::ValueKind::Integer)&&value.index<body.literals.size()&&!body.literals[value.index].high){
        auto n=body.literals[value.index].low&mask(bits);return {true,bits,n,n};
    }
    return {false,bits,0,0};
}
LowirValueInterval merge(LowirValueInterval a,LowirValueInterval b){
    if(!a.known||!b.known||a.width!=b.width)return {false,a.width,0,0};
    return {true,a.width,std::min(a.minimum,b.minimum),std::max(a.maximum,b.maximum)};
}
}
LowirValueIntervals lowir_value_intervals(const lowir::FunctionBody& body,const ConstPropResult& constants,std::size_t rounds){
    LowirValueIntervals result;result.temps.resize(body.temps.size());
    for(std::size_t i=0;i<body.temps.size();++i){
        auto bits=width(body.temps[i].type);auto& row=result.temps[i];row.width=bits;
        if(bits&&i<constants.temps.size()&&constants.temps[i].state==ConstState::known&&constants.temps[i].value){
            auto n=*constants.temps[i].value&mask(bits);row={true,bits,n,n};
        }
    }
    using O=lowir::Opcode;using B=lowir::BinaryOp;
    for(std::size_t pass=0;pass<rounds;++pass){
        bool changed=false;
        for(const auto& inst:body.instructions){
            if(inst.result>=result.temps.size())continue;
            auto& out=result.temps[inst.result];if(out.known||!out.width)continue;
            auto get=[&](lowir::Value v){return operand(body,v,out.width,result.temps);};
            LowirValueInterval next{false,out.width,0,0};
            if(inst.op==O::Const||inst.op==O::Copy)next=get(inst.ops[0]);
            else if(inst.op==O::Select)next=merge(get(inst.ops[1]),get(inst.ops[2]));
            else if(inst.op==O::Phi&&inst.extra_count>=2&&inst.extra_count%2==0&&
                inst.extra_first<=body.operands.size()&&inst.extra_count<=body.operands.size()-inst.extra_first){
                next=get(body.operands[inst.extra_first+1]);
                for(std::size_t i=3;i<inst.extra_count;i+=2)next=merge(next,get(body.operands[inst.extra_first+i]));
            }else if(inst.op==O::Binary){
                auto a=get(inst.ops[0]),b=get(inst.ops[1]);
                if(a.known&&b.known){
                    auto op=static_cast<B>(inst.sub);
                    if(op==B::Add&&a.maximum<=mask(out.width)-b.maximum)
                        next={true,out.width,a.minimum+b.minimum,a.maximum+b.maximum};
                    else if(op==B::Sub&&a.minimum>=b.maximum)
                        next={true,out.width,a.minimum-b.maximum,a.maximum-b.minimum};
                }
            }
            if(next.known){out=next;changed=true;}
        }
        if(!changed){result.converged=true;break;}
    }
    return result;
}
}

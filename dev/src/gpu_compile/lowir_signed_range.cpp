#include "lowir_signed_range.hpp"
#include "lowir_signed_cast_range.hpp"
#include "signed_interval_batch.hpp"
#include <algorithm>
#include <limits>
namespace cxc { namespace gpu_compile {
namespace {
unsigned width(lowir::Type type) {
    using K=lowir::TypeKind;
    switch(type.kind()) {
    case K::I1:return 1;
    case K::I8:case K::U8:return 8;
    case K::I16:case K::U16:return 16;
    case K::I32:case K::U32:return 32;
    case K::I64:return 64;
    default:return 0;
    }
}
std::int64_t minimum(unsigned bits){return bits==64?INT64_MIN:-(std::int64_t{1}<<(bits-1));}
std::int64_t maximum(unsigned bits){return bits==64?INT64_MAX:(std::int64_t{1}<<(bits-1))-1;}
std::int64_t signed_bits(std::uint64_t value,unsigned bits) {
    if(bits==64) {
        if(value<=static_cast<std::uint64_t>(INT64_MAX))return static_cast<std::int64_t>(value);
        return -1-static_cast<std::int64_t>(UINT64_MAX-value);
    }
    const auto mask=(std::uint64_t{1}<<bits)-1;
    value&=mask;
    if(value&(std::uint64_t{1}<<(bits-1)))return -1-static_cast<std::int64_t>(mask-value);
    return static_cast<std::int64_t>(value);
}
SignedRange operand(const lowir::FunctionBody& body,lowir::Value value,unsigned bits,
                    const std::vector<SignedRange>& ranges) {
    if(!bits)return {};
    if(value.is(lowir::ValueKind::Temp)&& value.index<ranges.size()&&ranges[value.index].width==bits)
        return ranges[value.index];
    if(value.is(lowir::ValueKind::Integer)&&value.index<body.literals.size()) {
        const auto& literal=body.literals[value.index];
        if(literal.high!=0 && literal.high!=UINT64_MAX)return {false,bits,0,0};
        const auto n=signed_bits(literal.low,bits);return {true,bits,n,n};
    }
    return {false,bits,0,0};
}
SignedRange merge(SignedRange a,SignedRange b){
    if(!a.known||!b.known||a.width!=b.width)return {false,a.width,0,0};
    return {true,a.width,std::min(a.minimum,b.minimum),std::max(a.maximum,b.maximum)};
}
bool add(std::int64_t a,std::int64_t b,unsigned bits,std::int64_t& out){
    if((b>0&&a>maximum(bits)-b)||(b<0&&a<minimum(bits)-b))return false;
    out=a+b;return true;
}
bool subtract(std::int64_t a,std::int64_t b,unsigned bits,std::int64_t& out){
    if((b>0&&a<minimum(bits)+b)||(b<0&&a>maximum(bits)+b))return false;
    out=a-b;return true;
}
}
LowirSignedRanges lowir_signed_ranges(const lowir::FunctionBody& body,const ConstPropResult& constants,std::size_t rounds,Device requested){
    LowirSignedRanges result;result.temps.resize(body.temps.size());
    for(std::size_t i=0;i<body.temps.size();++i){
        auto& row=result.temps[i];row.width=width(body.temps[i].type);
        if(row.width && constants.converged && i<constants.temps.size() &&
           constants.temps[i].state==ConstState::known && constants.temps[i].value){
            auto v=signed_bits(*constants.temps[i].value,row.width);row={true,row.width,v,v};
        }
    }
    using O=lowir::Opcode;using B=lowir::BinaryOp;
    for(std::size_t round=0;round<rounds;++round){
        bool changed=false;
        std::vector<SignedIntervalInput> transfers;
        std::vector<lowir::TempId> outputs;
        for(const auto& inst:body.instructions){
            if(inst.result>=result.temps.size())continue;
            auto& out=result.temps[inst.result];
            if(out.known||!out.width||inst.flags)continue;
            auto get=[&](lowir::Value value){return operand(body,value,out.width,result.temps);};
            SignedRange next{false,out.width,0,0};
            if(inst.op==O::Const||inst.op==O::Copy)next=get(inst.ops[0]);
            else if(inst.op==O::Compare)next={true,out.width,out.width==1?-1:0,out.width==1?0:1};
            else if(inst.op==O::Select) {
                if (signed_interval_width(out.width)) {
                    SignedIntervalInput transfer; transfer.op = SignedIntervalOp::select;
                    transfer.width = out.width; transfer.lhs = get(inst.ops[1]); transfer.rhs = get(inst.ops[2]);
                    transfer.condition = operand(body, inst.ops[0], 1, result.temps);
                    if (transfer.condition.width == 1) transfer.condition.width = 8;
                    transfers.push_back(transfer); outputs.push_back(inst.result);
                } else next=merge(get(inst.ops[1]),get(inst.ops[2]));
            }
            else if(inst.op==O::Phi&&inst.extra_count>=2&&inst.extra_count%2==0&&
                inst.extra_first<=body.operands.size()&&inst.extra_count<=body.operands.size()-inst.extra_first){
                next=get(body.operands[inst.extra_first+1]);
                for(std::size_t i=3;i<inst.extra_count;i+=2)next=merge(next,get(body.operands[inst.extra_first+i]));
            }else if(inst.op==O::Binary){
                const auto a=get(inst.ops[0]),b=get(inst.ops[1]);
                if(a.known&&b.known){
                    auto op=static_cast<B>(inst.sub);std::int64_t lo,hi;
                    if ((op == B::Add || op == B::Sub || op == B::Mul) && signed_interval_width(out.width)) {
                        SignedIntervalInput transfer; transfer.op = op == B::Add ? SignedIntervalOp::add : op == B::Sub ? SignedIntervalOp::sub : SignedIntervalOp::mul;
                        transfer.width = out.width; transfer.lhs = a; transfer.rhs = b;
                        transfers.push_back(transfer); outputs.push_back(inst.result);
                    } else {
                        if(op==B::Add&&add(a.minimum,b.minimum,out.width,lo)&&add(a.maximum,b.maximum,out.width,hi))
                            next={true,out.width,lo,hi};
                        if(op==B::Sub&&subtract(a.minimum,b.maximum,out.width,lo)&&subtract(a.maximum,b.minimum,out.width,hi))
                            next={true,out.width,lo,hi};
                    }
                }
            }else if(inst.op==O::Convert) {
                next=lowir_signed_cast_range(body,inst,result.temps);
            }
            if(next.known){out=next;changed=true;}
        }
        if (!transfers.empty()) {
            auto batch = signed_interval_batch(transfers, requested);
            if (!batch) { result.device_error = batch.error; return result; }
            if (batch.used == Device::gpu) ++result.gpu_batches;
            else ++result.cpu_batches;
            for (std::size_t i = 0; i < outputs.size(); ++i) {
                auto& row = result.temps[outputs[i]];
                if (!row.known && batch.value[i].known) { row = batch.value[i]; changed = true; }
            }
        }
        if(!changed){result.converged=true;break;}
    }
    return result;
}
} }

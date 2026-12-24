#include "lowir_integer_lean.hpp"

#include <sstream>
#include "lowir/instruction.h"

namespace cxc { namespace formal {
namespace {

struct ValueExpr {
    std::string text;
    unsigned width = 0;
    bool known = false;
};

unsigned width(lowir::Type type)
{
    using lowir::TypeKind;
    switch(type.kind()) {
    case TypeKind::I1: return 1;
    case TypeKind::I8: case TypeKind::U8: return 8;
    case TypeKind::I16: case TypeKind::U16: return 16;
    case TypeKind::I32: case TypeKind::U32: return 32;
    case TypeKind::I64: return 64;
    default: return 0;
    }
}

std::string temp_name(lowir::TempId id) { return "t" + std::to_string(id); }

ValueExpr operand(const lowir::FunctionBody& body,const std::vector<ValueExpr>& values,
                  lowir::Value value,unsigned bits)
{
    if(value.is(lowir::ValueKind::Temp) && value.index<values.size()) {
        const auto& v=values[value.index];
        if(v.known && v.width==bits) return v;
    }
    if(value.is(lowir::ValueKind::Integer) && value.index<body.literals.size() && bits) {
        const auto& v=body.literals[value.index];
        if(!v.high) return {"BitVec.ofNat "+std::to_string(bits)+" "+std::to_string(v.low),bits,true};
    }
    return {};
}

const char* binop(std::uint8_t code)
{
    using lowir::BinaryOp;
    switch(static_cast<BinaryOp>(code)) {
    case BinaryOp::Add: return "+";
    case BinaryOp::Sub: return "-";
    case BinaryOp::Mul: return "*";
    case BinaryOp::And: return "&&&";
    case BinaryOp::Or: return "|||";
    case BinaryOp::Xor: return "^^^";
    default: return nullptr;
    }
}
}

LowirIntegerLeanResult emit_lowir_integer_lean(const lowir::Program& program)
{
    LowirIntegerLeanResult out;
    out.source="import Std\n\n";
    for(lowir::SymbolId sid=0;sid<program.symbols.size();++sid) {
        const auto& symbol=program.symbols[sid];
        if(symbol.kind!=lowir::SymbolKind::FunctionDefinition) continue;
        ++out.functions_seen;
        const lowir::FunctionBody* body_ptr=nullptr;
        if(symbol.detail<program.functions.size()) body_ptr=program.functions[symbol.detail].body.get();
        auto reject=[&](lowir::InstId id,const std::string& reason) {
            out.complete=false;
            LowirIntegerLeanDiagnostic d;
            d.symbol=sid; d.instruction=id; d.reason=reason;
            if(body_ptr && id<body_ptr->instructions.size()) d.location=body_ptr->location_of(body_ptr->instructions[id]);
            out.diagnostics.push_back(std::move(d));
        };
        if(!body_ptr) { reject(lowir::kNoId,"function body is unavailable"); continue; }
        const auto& body=*body_ptr;
        if(body.layout.size()!=1 || body.layout.front()>=body.blocks.size()) {
            reject(lowir::kNoId,"control flow or invalid single-block body is unsupported");
            continue;
        }
        if(body.parameter_count>body.temps.size()) {
            reject(lowir::kNoId,"invalid parameter count"); continue;
        }
        std::vector<ValueExpr> values(body.temps.size());
        std::ostringstream definition;
        definition<<"def lowir_fn_"<<sid<<" ";
        bool bad=false;
        auto fail=[&](lowir::InstId id,const std::string& reason) { reject(id,reason); bad=true; };
        for(lowir::TempId i=0;i<body.parameter_count;++i) {
            const auto bits=width(body.temps[i].type);
            if(!bits) { fail(lowir::kNoId,"unsupported integer parameter width"); break; }
            values[i]={temp_name(i),bits,true};
            definition<<"("<<temp_name(i)<<" : BitVec "<<bits<<") ";
        }
        if(bad) continue;
        const auto& block=body.blocks[body.layout.front()];
        std::ostringstream statements;
        std::uint32_t count=0;
        bool returned=false;
        unsigned result_width=0;
        auto id=block.first;
        for(std::size_t steps=0;id!=lowir::kNoId;++steps) {
            if(id>=body.instructions.size() || steps>=body.instructions.size()) { fail(id,"invalid instruction chain"); break; }
            const auto& inst=body.instructions[id];
            if(inst.flags!=0) { fail(id,"instruction flags or poison semantics are unsupported"); break; }
            const auto bits=width(inst.type);
            if(!bits) { fail(id,"unsupported integer width"); break; }
            if(inst.op==lowir::Opcode::Return) {
                const auto value=operand(body,values,inst.ops[0],bits);
                if(!value.known || id!=block.last || inst.next!=lowir::kNoId) {
                    fail(id,"invalid return operand or terminator"); break;
                }
                result_width=bits; returned=true;
                statements<<"  "<<value.text<<"\n\n";
                break;
            }
            if(inst.op!=lowir::Opcode::Binary && inst.op!=lowir::Opcode::Const && inst.op!=lowir::Opcode::Copy) {
                fail(id,"memory, foreign semantics, control flow, or unsupported instruction"); break;
            }
            if(inst.result>=values.size() || values[inst.result].known || width(body.temps[inst.result].type)!=bits) {
                fail(id,"invalid or mismatched result temporary"); break;
            }
            const auto left=operand(body,values,inst.ops[0],bits);
            if(!left.known) { fail(id,"invalid or undefined operand"); break; }
            std::string expression=left.text;
            if(inst.op==lowir::Opcode::Binary) {
                const auto operation=binop(inst.sub);
                const auto right=operand(body,values,inst.ops[1],bits);
                if(!operation) { fail(id,"unsupported binary operation"); break; }
                if(!right.known) { fail(id,"invalid or undefined operand"); break; }
                expression="("+left.text+" "+operation+" "+right.text+")";
            }
            const auto name=temp_name(inst.result);
            statements<<"  let "<<name<<" : BitVec "<<bits<<" := "<<expression<<"\n";
            values[inst.result]={name,bits,true};
            ++count;
            id=inst.next;
        }
        if(!bad && !returned) fail(lowir::kNoId,"function has no single final return");
        if(bad) continue;
        definition<<": BitVec "<<result_width<<" :=\n"<<statements.str();
        out.source+=definition.str();
        out.instructions_emitted+=count;
        ++out.functions_emitted;
    }
    return out;
}
} }

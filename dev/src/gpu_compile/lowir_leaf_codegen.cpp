#include "lowir_leaf_codegen.hpp"
#include "target_model.h"

namespace gpu_compile {
namespace {
using namespace lowir;
bool i32(Type type) {
    return type.kind()==TypeKind::I32 || type.kind()==TypeKind::U32;
}
bool i64(Type type) {
    // LowIR i64 is sign-neutral. Signed operations (such as Shr) and
    // unsigned operations (such as UShr) carry their own interpretation.
    return type.kind()==TypeKind::I64;
}
bool integer32(Type type) { return i32(type); }
bool integer64(Type type) { return i64(type); }
bool supported_abi(target_model::Target selected,Target& target,Abi& abi) {
    const auto cc=target_model::describe(selected).calling_convention;
    if(cc==target_model::CallingConvention::SysVAmd64 || cc==target_model::CallingConvention::DarwinAmd64) {
        target=Target::X86_64; abi=Abi::SysV; return true;
    }
    if(cc==target_model::CallingConvention::Aapcs64 || cc==target_model::CallingConvention::DarwinAarch64) {
        target=Target::AArch64; abi=Abi::AAPCS64; return true;
    }
    return false;
}
bool literal32(const FunctionBody& body,Value operand,std::uint32_t& bits) {
    if(!operand.is(ValueKind::Integer) || operand.index>=body.literals.size()) return false;
    const auto& value=body.literals[operand.index];
    if(value.high!=0) return false;
    bits=static_cast<std::uint32_t>(value.low);
    return true;
}
bool literal64(const FunctionBody& body,Value operand,std::uint64_t& bits) {
    if(!operand.is(ValueKind::Integer) || operand.index>=body.literals.size()) return false;
    const auto& value=body.literals[operand.index];
    bits=value.low;
    return true;
}
bool shift_literal(const FunctionBody& body,Value operand,unsigned width,std::int32_t& count) {
    if(!operand.is(ValueKind::Integer) || operand.index>=body.literals.size()) return false;
    const auto& value=body.literals[operand.index];
    // Do not truncate negative, oversized or wide literals into an accepted
    // count: the native selector retains all other shift shapes.
    if(value.high!=0 || value.low>=width) return false;
    count=static_cast<std::int32_t>(value.low);
    return true;
}
bool temp(Value value,TempId id) { return value.is(ValueKind::Temp) && value.index==id; }

bool compare_operation(std::uint16_t sub,cxc::gpu_compile::CompareOp& op) {
    // LowIR compare sub-op values follow the declared predicate order.
    switch(static_cast<lowir::ComparePredicate>(sub)) {
        case lowir::ComparePredicate::Eq: op=cxc::gpu_compile::CompareOp::eq; return true;
        case lowir::ComparePredicate::Ne: op=cxc::gpu_compile::CompareOp::ne; return true;
        case lowir::ComparePredicate::Lt: op=cxc::gpu_compile::CompareOp::lt; return true;
        case lowir::ComparePredicate::Le: op=cxc::gpu_compile::CompareOp::le; return true;
        case lowir::ComparePredicate::Gt: op=cxc::gpu_compile::CompareOp::gt; return true;
        case lowir::ComparePredicate::Ge: op=cxc::gpu_compile::CompareOp::ge; return true;
        case lowir::ComparePredicate::Ult: op=cxc::gpu_compile::CompareOp::ult; return true;
        case lowir::ComparePredicate::Ule: op=cxc::gpu_compile::CompareOp::ule; return true;
        case lowir::ComparePredicate::Ugt: op=cxc::gpu_compile::CompareOp::ugt; return true;
        case lowir::ComparePredicate::Uge: op=cxc::gpu_compile::CompareOp::uge; return true;
    }
    return false;
}

bool direct_parameter(const Program& program,const FunctionBody& body,const Signature& sig,
                      unsigned index,Type type) {
    if(index>=sig.parameter_count || index>=body.temps.size()) return false;
    const auto& parameter=program.parameters[sig.first_parameter+index];
    return parameter.type==type && body.temps[index].type==type &&
           parameter.pass==ir_model::PPM_DIRECT && !parameter.classes && !parameter.object_bytes;
}
bool direct_result(const Signature& sig) {
    return !sig.boundary.result_classes && !sig.boundary.this_return &&
           sig.boundary.returns==ir_model::CRM_DEFAULT;
}
bool identity_type(Type type,IdentityScalar& scalar) {
    if(i32(type)) scalar=IdentityScalar::I32;
    else if(i64(type)) scalar=IdentityScalar::I64;
    else if(type.kind()==TypeKind::F32) scalar=IdentityScalar::F32;
    else if(type.kind()==TypeKind::F64) scalar=IdentityScalar::F64;
    else return false;
    return true;
}
bool const_operation(std::uint16_t sub,ConstBinaryOp& op) {
    switch(static_cast<lowir::BinaryOp>(sub)) {
    case lowir::BinaryOp::Add: op=ConstBinaryOp::Add; return true;
    case lowir::BinaryOp::Sub: op=ConstBinaryOp::Sub; return true;
    case lowir::BinaryOp::And: op=ConstBinaryOp::And; return true;
    case lowir::BinaryOp::Or: op=ConstBinaryOp::Or; return true;
    case lowir::BinaryOp::Xor: op=ConstBinaryOp::Xor; return true;
    case lowir::BinaryOp::Mul: op=ConstBinaryOp::Mul; return true;
    default: return false;
    }
}
bool compound_operation(std::uint16_t sub,BinaryOp& op) {
    switch(static_cast<lowir::BinaryOp>(sub)) {
    case lowir::BinaryOp::Add:op=BinaryOp::Add;return true;
    case lowir::BinaryOp::Sub:op=BinaryOp::Sub;return true;
    case lowir::BinaryOp::And:op=BinaryOp::And;return true;
    case lowir::BinaryOp::Or:op=BinaryOp::Or;return true;
    case lowir::BinaryOp::Xor:op=BinaryOp::Xor;return true;
    case lowir::BinaryOp::Mul:op=BinaryOp::Mul;return true;
    default:return false;
    }
}
bool byte_displacement(const FunctionBody& body,const Instruction& inst,std::int64_t& displacement) {
    if(inst.op!=Opcode::Index || !temp(inst.ops[0],0) || inst.extra_count || inst.flags ||
       !inst.ops[1].is(ValueKind::Integer) || inst.ops[1].index>=body.literals.size() ||
       !inst.ops[2].is(ValueKind::None) || inst.result>=body.temps.size() ||
       !body.temps[inst.result].type.is_pointer())return false;
    const auto& value=body.literals[inst.ops[1].index];
    const auto index=static_cast<std::int64_t>(value.low);
    const auto size=lowir::storage_bytes(inst.type);
    if(value.high!=(index<0?UINT64_MAX:0) || !size || size>static_cast<std::uint64_t>(INT64_MAX))return false;
    const auto scale=static_cast<std::int64_t>(size);
    if(index>INT64_MAX/scale || index<INT64_MIN/scale)return false;
    displacement=index*scale;
    return true;
}
bool float_operation(std::uint16_t sub,FloatOp& op) {
    switch(static_cast<lowir::BinaryOp>(sub)) {
    case lowir::BinaryOp::Add: op=FloatOp::Add; return true;
    case lowir::BinaryOp::Sub: op=FloatOp::Sub; return true;
    case lowir::BinaryOp::Mul: op=FloatOp::Mul; return true;
    case lowir::BinaryOp::Div: op=FloatOp::Div; return true;
    default: return false;
    }
}

bool conditional_literal32(const FunctionBody& body,Value operand,std::uint32_t& bits) {
    if(!operand.is(ValueKind::Integer) || operand.index>=body.literals.size()) return false;
    const auto& literal=body.literals[operand.index];
    const bool unsigned_value=literal.high==0 && literal.low<=UINT32_MAX;
    const bool signed_value=literal.high==UINT64_MAX && literal.low>=UINT64_C(0xffffffff80000000);
    if(!unsigned_value && !signed_value) return false;
    bits=static_cast<std::uint32_t>(literal.low);
    return true;
}

bool conditional_return(const FunctionBody& body,BlockId block_id,Type result,
                        std::uint32_t& bits,InstId& value_site,InstId& return_site,
                        std::uint32_t& instruction_count) {
    if(block_id>=body.blocks.size()) return false;
    const auto& block=body.blocks[block_id];
    if(block.first>=body.instructions.size() || block.last>=body.instructions.size()) return false;
    const auto& ret=body.instructions[block.last];
    if(ret.op!=Opcode::Return || ret.type!=result || ret.flags || ret.next!=kNoId || ret.extra_count ||
       !ret.ops[1].is(ValueKind::None) || !ret.ops[2].is(ValueKind::None)) return false;
    value_site=kNoId; return_site=block.last;
    if(block.first==block.last) {
        if(!conditional_literal32(body,ret.ops[0],bits)) return false;
        ++instruction_count;
        return true;
    }
    const auto& value=body.instructions[block.first];
    if(value.op!=Opcode::Const || value.flags || value.extra_count || value.next!=block.last ||
       value.type!=result || value.result<body.parameter_count || value.result>=body.temps.size() ||
       body.temps[value.result].type!=result || !temp(ret.ops[0],value.result) ||
       !value.ops[1].is(ValueKind::None) || !value.ops[2].is(ValueKind::None) ||
       !conditional_literal32(body,value.ops[0],bits)) return false;
    value_site=block.first;
    instruction_count+=2;
    return true;
}

bool conditional_leaf(const Program& program,const FunctionBody& body,const Signature& sig,
                      LeafDescriptor& leaf) {
    if(body.layout.size()!=3 || sig.parameter_count!=1 || body.temps.empty() ||
       !i32(sig.result) || !body.code_labels.empty()) return false;
    const auto& parameter=program.parameters[sig.first_parameter];
    if(!i32(parameter.type) || parameter.type!=body.temps[0].type ||
       parameter.pass!=ir_model::PPM_DIRECT || parameter.classes || parameter.object_bytes ||
       sig.boundary.result_classes || sig.boundary.this_return ||
       sig.boundary.returns!=ir_model::CRM_DEFAULT) return false;
    const auto entry_id=body.layout[0];
    if(entry_id>=body.blocks.size()) return false;
    const auto& entry=body.blocks[entry_id];
    if(entry.first!=entry.last || entry.first>=body.instructions.size()) return false;
    const auto& branch=body.instructions[entry.first];
    if(branch.op!=Opcode::Branch || !branch.type.is_void() || branch.flags || branch.extra_count ||
       branch.sub!=static_cast<std::uint8_t>(BranchPrediction::None) || branch.next!=kNoId ||
       !temp(branch.ops[0],0) || !branch.ops[1].is(ValueKind::Block) ||
       !branch.ops[2].is(ValueKind::Block)) return false;
    const auto true_id=branch.ops[1].index, false_id=branch.ops[2].index;
    if(true_id==false_id || true_id==entry_id || false_id==entry_id ||
       !((body.layout[1]==true_id && body.layout[2]==false_id) ||
         (body.layout[1]==false_id && body.layout[2]==true_id))) return false;
    ConditionalSites sites;
    sites.branch=entry.first; sites.instruction_count=1;
    std::uint32_t true_value=0,false_value=0;
    if(!conditional_return(body,true_id,sig.result,true_value,sites.true_value,sites.true_return,sites.instruction_count) ||
       !conditional_return(body,false_id,sig.result,false_value,sites.false_value,sites.false_return,sites.instruction_count)) return false;
    leaf.kind=LeafKind::ConditionalI32;
    leaf.conditional={leaf.target,leaf.abi,true_value,false_value};
    leaf.conditional_sites=sites;
    leaf.status=LeafStatus::Ok;
    return true;
}
}

LeafDescriptor describe_leaf(const lowir::Program& program,lowir::SymbolId symbol) {
    using namespace lowir;
    LeafDescriptor leaf; leaf.symbol=symbol;
    if(symbol>=program.symbols.size()) return leaf;
    const auto& entry=program.symbols[symbol];
    if(entry.kind!=SymbolKind::FunctionDefinition || entry.detail>=program.functions.size()) return leaf;
    const auto& function=program.functions[entry.detail];
    if(!function.body || function.signature>=program.signatures.size()) return leaf;
    const auto& body=*function.body;
    const auto& sig=program.signatures[function.signature];
    if(!supported_abi(program.target,leaf.target,leaf.abi)) { leaf.status=LeafStatus::UnsupportedAbi; return leaf; }
    if(sig.boundary.arity!=ir_model::CAM_FIXED || sig.parameter_count!=body.parameter_count ||
       sig.first_parameter>program.parameters.size() || sig.parameter_count>program.parameters.size()-sig.first_parameter ||
       body.layout.empty() || !body.slots.empty()) return leaf;
    if(body.layout.size()==3) {
        conditional_leaf(program,body,sig,leaf);
        return leaf;
    }
    if(body.layout.size()!=1 || body.layout.front()>=body.blocks.size()) return leaf;
    const auto& block=body.blocks[body.layout.front()];
    if(block.first>=body.instructions.size() || block.last>=body.instructions.size()) return leaf;
    const auto& first=body.instructions[block.first];
    const auto& ret=body.instructions[block.last];
    if(ret.op!=Opcode::Return || ret.flags || ret.next!=kNoId || ret.type!=sig.result) return leaf;
    if(((leaf.target==Target::X86_64 && leaf.abi==Abi::SysV) || (leaf.target==Target::AArch64 && leaf.abi==Abi::AAPCS64)) && sig.parameter_count>=1 && sig.parameter_count<=6 &&
       direct_result(sig) && (i32(sig.result)||integer64(sig.result)) && !ret.extra_count &&
       ret.ops[0].is(ValueKind::Temp) && ret.ops[1].is(ValueKind::None) && ret.ops[2].is(ValueKind::None)) {
        bool supported=true;
        for(unsigned i=0;i<sig.parameter_count;++i)
            if(!direct_parameter(program,body,sig,i,sig.result)) supported=false;
        if(supported) {
            IntegerBlockIR ir; ir.target=leaf.target; ir.abi=leaf.abi;
            ir.parameter_count=static_cast<std::uint8_t>(sig.parameter_count);
            ir.width=integer64(sig.result)?64:32;
            std::vector<std::uint16_t> dense(body.temps.size(),0xffff);
            for(unsigned i=0;i<sig.parameter_count;++i) dense[i]=static_cast<std::uint16_t>(i);
            auto id=block.first;
            while(id!=block.last && id<body.instructions.size() && ir.instruction_count<32) {
                const auto& inst=body.instructions[id];
                if(inst.op!=Opcode::Binary || (inst.flags & ~lowir::IF_NO_WRAP) || inst.extra_count || inst.type!=sig.result ||
                    inst.result>=dense.size() || dense[inst.result]!=0xffff ||
                    body.temps[inst.result].type!=sig.result ||
                    !inst.ops[0].is(ValueKind::Temp) || !inst.ops[1].is(ValueKind::Temp) ||
                    !inst.ops[2].is(ValueKind::None) || inst.ops[0].index>=dense.size() || inst.ops[1].index>=dense.size() ||
                    dense[inst.ops[0].index]==0xffff || dense[inst.ops[1].index]==0xffff) break;
                IntegerBlockOp op;
                switch(static_cast<lowir::BinaryOp>(inst.sub)) {
                    case lowir::BinaryOp::Add: op=IntegerBlockOp::Add; break;
                    case lowir::BinaryOp::Sub: op=IntegerBlockOp::Sub; break;
                    case lowir::BinaryOp::And: op=IntegerBlockOp::And; break;
                    case lowir::BinaryOp::Or: op=IntegerBlockOp::Or; break;
                    case lowir::BinaryOp::Xor: op=IntegerBlockOp::Xor; break;
                    case lowir::BinaryOp::Mul: op=IntegerBlockOp::Mul; break;
                    default: supported=false; break;
                }
                if(!supported) break;
                // No-wrap constrains defined source inputs. The width-specific
                // machine instruction implements those inputs directly.
                if ((inst.flags & lowir::IF_NO_WRAP) && op != IntegerBlockOp::Add &&
                    op != IntegerBlockOp::Sub && op != IntegerBlockOp::Mul) break;
                const auto destination=static_cast<std::uint16_t>(sig.parameter_count+ir.instruction_count);
                ir.instructions[ir.instruction_count]={op,destination,dense[inst.ops[0].index],dense[inst.ops[1].index]};
                leaf.integer_block_sites[ir.instruction_count]=id;
                dense[inst.result]=destination; ++ir.instruction_count;
                id=inst.next;
            }
            if(supported && id==block.last && ir.instruction_count>=3 && ret.ops[0].index<dense.size() &&
                dense[ret.ops[0].index]!=0xffff) {
                ir.return_value=dense[ret.ops[0].index];
                leaf.kind=LeafKind::IntegerBlock; leaf.integer_block=ir; leaf.status=LeafStatus::Ok; return leaf;
            }
        }
    }
    if(block.first==block.last && sig.parameter_count>0 && sig.parameter_count<=3 &&
       direct_result(sig) && !ret.extra_count && ret.ops[0].is(ValueKind::Temp) &&
       ret.ops[0].index<sig.parameter_count && ret.ops[1].is(ValueKind::None) &&
       ret.ops[2].is(ValueKind::None)) {
        IdentityScalar scalar{};
        if(!identity_type(sig.result,scalar)) return leaf;
        for(unsigned i=0;i<sig.parameter_count;++i)
            if(!direct_parameter(program,body,sig,i,sig.result)) return leaf;
        leaf.kind=LeafKind::Identity;
        leaf.identity={leaf.target,leaf.abi,scalar,static_cast<std::uint8_t>(sig.parameter_count),
                       static_cast<std::uint8_t>(ret.ops[0].index)};
        leaf.status=LeafStatus::Ok;
        return leaf;
    }
    std::uint32_t value=0;
    if(!sig.parameter_count && integer64(sig.result)) {
        std::uint64_t wide=0;
        if((block.first==block.last && literal64(body,ret.ops[0],wide)) ||
           (block.first!=block.last && first.next==block.last && first.op==Opcode::Const && !first.flags &&
            first.type==sig.result && first.result<body.temps.size() && body.temps[first.result].type==sig.result && temp(ret.ops[0],first.result) &&
            literal64(body,first.ops[0],wide))) {
            leaf.kind=LeafKind::ConstantI64; leaf.constant64=wide; leaf.status=LeafStatus::Ok;
        }
        return leaf;
    }
    if(!sig.parameter_count && i32(sig.result)) {
        if((block.first==block.last && literal32(body,ret.ops[0],value)) ||
           (block.first!=block.last && first.next==block.last && first.op==Opcode::Const && !first.flags &&
            i32(first.type) && first.result<body.temps.size() && body.temps[first.result].type==first.type && temp(ret.ops[0],first.result) &&
            literal32(body,first.ops[0],value))) {
            leaf.kind=LeafKind::ConstantI32; leaf.constant=value; leaf.status=LeafStatus::Ok;
        }
        return leaf;
    }
    if(leaf.target==Target::X86_64 && leaf.abi==Abi::SysV &&
       (sig.parameter_count==3 || sig.parameter_count==4) && direct_result(sig) &&
       (i32(sig.result)||i64(sig.result)) && first.op==Opcode::Compare &&
       first.type==sig.result && first.next!=block.last && first.next<body.instructions.size() &&
       !first.flags && !first.extra_count && temp(first.ops[0],0) && temp(first.ops[1],1) &&
       first.ops[2].is(ValueKind::None) && first.result>=body.parameter_count &&
       first.result<body.temps.size()) {
        bool direct=true;
        for(unsigned index=0;index<sig.parameter_count;++index)
            direct=direct && direct_parameter(program,body,sig,index,sig.result);
        const auto& select=body.instructions[first.next];
        const bool four=sig.parameter_count==4;
        cxc::gpu_compile::CompareOp predicate;
        if(direct && select.op==Opcode::Select && select.next==block.last &&
           !select.flags && !select.extra_count && select.type==sig.result &&
           select.result>=body.parameter_count && select.result<body.temps.size() &&
           select.result!=first.result && body.temps[select.result].type==sig.result &&
           temp(select.ops[0],first.result) && temp(select.ops[1],four?2:0) &&
           temp(select.ops[2],four?3:2) && temp(ret.ops[0],select.result) &&
           ret.ops[1].is(ValueKind::None) && ret.ops[2].is(ValueKind::None) &&
           !ret.extra_count && compare_operation(first.sub,predicate)) {
            leaf.integer_compare_select={cxc::gpu_compile::CompareTarget::x86_64,
                cxc::gpu_compile::CompareAbi::sysv,predicate,
                i64(sig.result)?std::uint8_t{64}:std::uint8_t{32},
                static_cast<std::uint8_t>(sig.parameter_count)};
            leaf.kind=LeafKind::IntegerCompareSelect;
            leaf.status=LeafStatus::Ok;
            return leaf;
        }
    }
    if(leaf.target==Target::AArch64 && leaf.abi==Abi::AAPCS64 &&
       sig.parameter_count==4 && direct_result(sig) && (i32(sig.result)||i64(sig.result)) &&
       first.op==Opcode::Compare && first.type==sig.result && first.next!=block.last &&
       first.next<body.instructions.size() && !first.flags && !first.extra_count &&
       temp(first.ops[0],0) && temp(first.ops[1],1) && first.ops[2].is(ValueKind::None) &&
       first.result>=body.parameter_count && first.result<body.temps.size() &&
       direct_parameter(program,body,sig,0,sig.result) && direct_parameter(program,body,sig,1,sig.result) &&
       direct_parameter(program,body,sig,2,sig.result) && direct_parameter(program,body,sig,3,sig.result)) {
        const auto& select=body.instructions[first.next];
        cxc::gpu_compile::CompareOp predicate;
        if(select.op==Opcode::Select && select.next==block.last && !select.flags && !select.extra_count &&
           select.type==sig.result && select.result<body.temps.size() && select.result>=body.parameter_count &&
           body.temps[select.result].type==sig.result && temp(select.ops[0],first.result) &&
           temp(select.ops[1],2) && temp(select.ops[2],3) && temp(ret.ops[0],select.result) &&
           ret.ops[1].is(ValueKind::None) && ret.ops[2].is(ValueKind::None) && !ret.extra_count &&
           compare_operation(first.sub,predicate)) {
            leaf.aarch64_compare_four_args={cxc::gpu_compile::CompareTarget::aarch64,cxc::gpu_compile::CompareAbi::aapcs64,
                predicate,i64(sig.result)?std::uint8_t{64}:std::uint8_t{32},4,cxc::gpu_compile::Aarch64CompareType::integer};
            leaf.kind=LeafKind::Aarch64CompareFourArgs;
            leaf.status=LeafStatus::Ok;
            return leaf;
        }
    }
    if(leaf.target==Target::AArch64 && leaf.abi==Abi::AAPCS64 &&
       sig.parameter_count==3 && direct_result(sig) && (i32(sig.result)||i64(sig.result)) &&
       first.op==Opcode::Compare && first.type==sig.result && first.next!=block.last &&
       first.next<body.instructions.size() && !first.flags && !first.extra_count &&
       temp(first.ops[0],0) && temp(first.ops[1],1) && first.ops[2].is(ValueKind::None) &&
       first.result>=body.parameter_count && first.result<body.temps.size() &&
       direct_parameter(program,body,sig,0,sig.result) && direct_parameter(program,body,sig,1,sig.result) &&
       direct_parameter(program,body,sig,2,sig.result)) {
        const auto& select=body.instructions[first.next];
        cxc::gpu_compile::CompareOp predicate;
        if(select.op==Opcode::Select && select.next==block.last && !select.flags && !select.extra_count &&
           select.type==sig.result && select.result<body.temps.size() && select.result>=body.parameter_count &&
           body.temps[select.result].type==sig.result && temp(select.ops[0],first.result) &&
           temp(select.ops[1],0) && temp(select.ops[2],2) && temp(ret.ops[0],select.result) &&
           ret.ops[1].is(ValueKind::None) && ret.ops[2].is(ValueKind::None) && !ret.extra_count &&
           compare_operation(first.sub,predicate)) {
            leaf.aarch64_compare_select={cxc::gpu_compile::CompareTarget::aarch64,cxc::gpu_compile::CompareAbi::aapcs64,
                predicate, i64(sig.result)?std::uint8_t{64}:std::uint8_t{32}, 3,
                cxc::gpu_compile::Aarch64CompareResult::select,cxc::gpu_compile::Aarch64CompareType::integer};
            leaf.kind=LeafKind::Aarch64CompareSelect;
            leaf.status=LeafStatus::Ok;
            return leaf;
        }
    }
    if(sig.parameter_count==2 && first.op==Opcode::Compare && first.next!=block.last &&
       first.next<body.instructions.size() && direct_result(sig) && (i32(sig.result)||i64(sig.result)) &&
       first.type==sig.result && !first.flags && !first.extra_count &&
       direct_parameter(program,body,sig,0,sig.result) && direct_parameter(program,body,sig,1,sig.result) &&
       temp(first.ops[0],0) && temp(first.ops[1],1) && first.result<body.temps.size() &&
       first.result>=body.parameter_count) {
        const auto& select=body.instructions[first.next];
        if(select.op==Opcode::Select && select.next==block.last && !select.flags && !select.extra_count &&
           select.type==sig.result && select.result<body.temps.size() &&
           body.temps[select.result].type==sig.result && temp(select.ops[0],first.result) &&
           temp(ret.ops[0],select.result) && !ret.extra_count) {
            const bool forward=temp(select.ops[1],0)&&temp(select.ops[2],1);
            const bool reverse=temp(select.ops[1],1)&&temp(select.ops[2],0);
            auto predicate=static_cast<lowir::ComparePredicate>(first.sub);
            bool is_min=false, is_signed=true, valid=true;
            switch(predicate) {
            case ComparePredicate::Lt:case ComparePredicate::Le:is_min=true;break;
            case ComparePredicate::Gt:case ComparePredicate::Ge:break;
            case ComparePredicate::Ult:case ComparePredicate::Ule:is_min=true;is_signed=false;break;
            case ComparePredicate::Ugt:case ComparePredicate::Uge:is_signed=false;break;
            default:valid=false;break;
            }
            if(valid && (forward||reverse)) {
                if(reverse)is_min=!is_min;
                leaf.kind=LeafKind::IntegerExtrema;
                leaf.extrema={leaf.target,leaf.abi,is_min?IntegerExtremaOp::Min:IntegerExtremaOp::Max,
                    is_signed?IntegerSignedness::Signed:IntegerSignedness::Unsigned,
                    i64(sig.result)?std::uint8_t{64}:std::uint8_t{32}};
                leaf.status=LeafStatus::Ok;return leaf;
            }
        }
    }
    if(block.first!=block.last && first.op==Opcode::Binary && first.next!=block.last &&
       first.next<body.instructions.size() && !first.flags && !first.extra_count &&
       sig.parameter_count==2 && direct_result(sig) && (i32(sig.result)||i64(sig.result)) &&
       first.type==sig.result && direct_parameter(program,body,sig,0,sig.result) &&
       direct_parameter(program,body,sig,1,sig.result) && temp(first.ops[0],0)&&temp(first.ops[1],1) &&
       first.ops[2].is(ValueKind::None) && first.result>=body.parameter_count && first.result<body.temps.size() && body.temps[first.result].type==sig.result) {
        const auto& second=body.instructions[first.next];
        BinaryOp op1,op2;
        if(second.op==Opcode::Binary && second.next==block.last && !second.flags && !second.extra_count &&
           second.type==sig.result && second.result>=body.parameter_count && second.result<body.temps.size() &&
           body.temps[second.result].type==sig.result && !ret.extra_count &&
           ret.ops[1].is(ValueKind::None) && ret.ops[2].is(ValueKind::None) && temp(second.ops[0],first.result) && (temp(second.ops[1],0)||temp(second.ops[1],1)) &&
           second.ops[2].is(ValueKind::None) && temp(ret.ops[0],second.result) &&
           compound_operation(first.sub,op1) && compound_operation(second.sub,op2)) {
            leaf.compound_integer={leaf.target,leaf.abi,op1,op2,
                temp(second.ops[1],0)?CompoundIntegerSource::Argument0:CompoundIntegerSource::Argument1,
                i64(sig.result)?std::uint8_t{64}:std::uint8_t{32}};
            if(encode_compound_integer_leaf(leaf.compound_integer).status==Status::Ok) {
                leaf.kind=LeafKind::CompoundInteger;leaf.status=LeafStatus::Ok;return leaf;
            }
        }
    }
    if(block.first!=block.last && sig.parameter_count>=1 && sig.parameter_count<=2 &&
       body.temps.size()>=sig.parameter_count && body.temps[0].type.is_pointer() &&
       direct_parameter(program,body,sig,0,body.temps[0].type) && direct_result(sig) &&
       !ret.extra_count && ret.ops[1].is(ValueKind::None) && ret.ops[2].is(ValueKind::None)) {
        const Instruction* access=&first;
        TempId address=0;
        std::int64_t displacement=0;
        if(first.op==Opcode::Index && first.next<body.instructions.size() &&
           first.next!=block.last && byte_displacement(body,first,displacement)) {
            address=first.result;
            access=&body.instructions[first.next];
        }
        if(access->next==block.last && !access->flags && !access->extra_count &&
           access->ops[2].is(ValueKind::None)) {
            if(sig.parameter_count==1 && access->op==Opcode::Load &&
               (i32(sig.result)||i64(sig.result)) && access->type==sig.result &&
               temp(access->ops[0],address) && access->ops[1].is(ValueKind::None) &&
               access->result<body.temps.size() && body.temps[access->result].type==sig.result &&
               temp(ret.ops[0],access->result)) {
                leaf.scalar_load={leaf.target,leaf.abi,i64(sig.result)?std::uint8_t{64}:std::uint8_t{32},displacement};
                if(encode_scalar_load_leaf(leaf.scalar_load).status==Status::Ok) {
                    leaf.kind=LeafKind::ScalarLoad;leaf.status=LeafStatus::Ok;return leaf;
                }
            } else if(sig.parameter_count==2 && access->op==Opcode::Store &&
               sig.result.is_void() && (i32(access->type)||i64(access->type)) &&
               access->result==kNoId && direct_parameter(program,body,sig,1,access->type) &&
               temp(access->ops[0],1) && temp(access->ops[1],address) && ret.ops[0].is(ValueKind::None)) {
                leaf.scalar_store={leaf.target,leaf.abi,i64(access->type)?ScalarStoreWidth::I64:ScalarStoreWidth::I32,displacement};
                if(encode_scalar_store_leaf(leaf.scalar_store).status==Status::Ok) {
                    leaf.kind=LeafKind::ScalarStore;leaf.status=LeafStatus::Ok;return leaf;
                }
            }
        }
    }
    if(block.first==block.last || first.next!=block.last || first.flags ||
       first.result>=body.temps.size() || first.result<body.parameter_count || !temp(ret.ops[0],first.result) ||
       first.extra_count!=0) return leaf;

    const Type result_type=sig.result;
    const Type produced_type=body.temps[first.result].type;
    if(direct_result(sig) && produced_type==result_type && !ret.extra_count &&
       ret.ops[1].is(ValueKind::None) && ret.ops[2].is(ValueKind::None)) {
        const bool float_source=first.type.kind()==TypeKind::F32 || first.type.kind()==TypeKind::F64;
        if(first.op==Opcode::Compare && (i32(result_type)||i64(result_type)) &&
           first.ops[2].is(ValueKind::None)) {
            if(sig.parameter_count==2 && float_source && direct_parameter(program,body,sig,0,first.type) &&
               direct_parameter(program,body,sig,1,first.type) && temp(first.ops[0],0) && temp(first.ops[1],1)) {
                FloatCompareOp op;
                switch(static_cast<ComparePredicate>(first.sub)) {
                case ComparePredicate::Eq:op=FloatCompareOp::Eq;break;
                case ComparePredicate::Ne:op=FloatCompareOp::Ne;break;
                case ComparePredicate::Lt:op=FloatCompareOp::Lt;break;
                case ComparePredicate::Le:op=FloatCompareOp::Le;break;
                case ComparePredicate::Gt:op=FloatCompareOp::Gt;break;
                case ComparePredicate::Ge:op=FloatCompareOp::Ge;break;
                default:return leaf;
                }
                leaf.kind=LeafKind::FloatCompare;
                leaf.float_comparison={leaf.target,leaf.abi,op,
                    first.type.kind()==TypeKind::F64?std::uint8_t{64}:std::uint8_t{32},
                    i64(result_type)?FloatCompareResult::I64:FloatCompareResult::I32};
                leaf.status=LeafStatus::Ok;return leaf;
            }
            if(sig.parameter_count==1 && (i32(first.type)||i64(first.type)) &&
               direct_parameter(program,body,sig,0,first.type) && temp(first.ops[0],0)) {
                cxc::gpu_compile::CompareOp op;std::uint64_t bits;
                if(compare_operation(first.sub,op) && literal64(body,first.ops[1],bits)) {
                    leaf.kind=LeafKind::ConstCompare;
                    leaf.constant_compare={leaf.target==Target::AArch64?cxc::gpu_compile::CompareTarget::aarch64:cxc::gpu_compile::CompareTarget::x86_64,
                        leaf.abi==Abi::AAPCS64?cxc::gpu_compile::CompareAbi::aapcs64:leaf.abi==Abi::Win64?cxc::gpu_compile::CompareAbi::win64:cxc::gpu_compile::CompareAbi::sysv,
                        op,i64(first.type)?std::uint8_t{64}:std::uint8_t{32},bits};
                    leaf.status=LeafStatus::Ok;return leaf;
                }
            }
        }
        if(leaf.target==Target::AArch64 && sig.parameter_count==3 &&
           first.op==Opcode::FusedMultiplyAdd && (result_type.kind()==TypeKind::F32||result_type.kind()==TypeKind::F64) &&
           first.type==result_type && produced_type==result_type && temp(first.ops[0],0)&&temp(first.ops[1],1)&&temp(first.ops[2],2) &&
           direct_parameter(program,body,sig,0,result_type)&&direct_parameter(program,body,sig,1,result_type)&&direct_parameter(program,body,sig,2,result_type)){
            leaf.kind=LeafKind::Fma;leaf.fma={leaf.target,leaf.abi,FmaIsa::AArch64ScalarFMADD,
                result_type.kind()==TypeKind::F64?std::uint8_t{64}:std::uint8_t{32}};
            leaf.status=LeafStatus::Ok;return leaf;
        }
        if (sig.parameter_count == 1 && first.op == Opcode::Unary && float_source &&
            first.type == result_type && produced_type == result_type &&
            temp(first.ops[0],0) && first.ops[1].is(ValueKind::None) &&
            first.ops[2].is(ValueKind::None) && direct_parameter(program,body,sig,0,result_type) &&
            static_cast<lowir::UnaryOp>(first.sub) == lowir::UnaryOp::Sqrt) {
            leaf.kind = LeafKind::FloatSqrt;
            leaf.float_sqrt = {leaf.target, leaf.abi, result_type.kind()==TypeKind::F64?std::uint8_t{64}:std::uint8_t{32}};
            leaf.status = LeafStatus::Ok;
            return leaf;
        }
        if (sig.parameter_count == 1 && first.op == Opcode::Convert &&
            static_cast<ConvertOp>(first.sub) == ConvertOp::FPToSI &&
            (result_type.kind() == TypeKind::I32 || result_type.kind() == TypeKind::I64) &&
            first.type == result_type && produced_type == result_type) {
            const auto source = convert_source_type(first);
            if ((source.kind() != TypeKind::F32 && source.kind() != TypeKind::F64) ||
                !direct_parameter(program,body,sig,0,source) || !temp(first.ops[0],0) ||
                !first.ops[1].is(ValueKind::None) || !first.ops[2].is(ValueKind::None)) return leaf;
            const bool wide = result_type.kind() == TypeKind::I64;
            const bool double_source = source.kind() == TypeKind::F64;
            const auto operation = double_source ? (wide ? FloatToIntOp::F64ToI64 : FloatToIntOp::F64ToI32) :
                                                    (wide ? FloatToIntOp::F32ToI64 : FloatToIntOp::F32ToI32);
            leaf.kind = LeafKind::FloatToInt;
            leaf.float_to_int = {leaf.target, leaf.abi, operation};
            leaf.status = LeafStatus::Ok;
            return leaf;
        }
        if(sig.parameter_count==1 && first.op==Opcode::Unary && float_source &&
           first.type==result_type && temp(first.ops[0],0) && first.ops[1].is(ValueKind::None) &&
           first.ops[2].is(ValueKind::None) && direct_parameter(program,body,sig,0,result_type) &&
           static_cast<lowir::UnaryOp>(first.sub)==lowir::UnaryOp::Neg) {
            leaf.kind=LeafKind::FloatUnary;
            leaf.float_unary={leaf.target,leaf.abi,FloatUnaryOp::Negate,
                result_type.kind()==TypeKind::F64?std::uint8_t{64}:std::uint8_t{32}};
            leaf.status=LeafStatus::Ok;return leaf;
        }
        if(sig.parameter_count==1 && first.op==Opcode::Convert &&
           (result_type.kind()==TypeKind::F32||result_type.kind()==TypeKind::F64)) {
            const auto source=convert_source_type(first);
            if(!direct_parameter(program,body,sig,0,source)||!temp(first.ops[0],0)||first.type!=result_type ||
               !first.ops[1].is(ValueKind::None)||!first.ops[2].is(ValueKind::None))return leaf;
            FloatConvertOp op;
            const auto mode=static_cast<ConvertOp>(first.sub);
            if(mode==ConvertOp::FPExt && source.kind()==TypeKind::F32 && result_type.kind()==TypeKind::F64)
                op=FloatConvertOp::F32ToF64;
            else if(mode==ConvertOp::FPTrunc && source.kind()==TypeKind::F64 && result_type.kind()==TypeKind::F32)
                op=FloatConvertOp::F64ToF32;
            else if(mode==ConvertOp::SIToFP && (source.kind()==TypeKind::I32||source.kind()==TypeKind::I64)) {
                if(source.kind()==TypeKind::I64)op=result_type.kind()==TypeKind::F64?FloatConvertOp::I64ToF64:FloatConvertOp::I64ToF32;
                else op=result_type.kind()==TypeKind::F64?FloatConvertOp::I32ToF64:FloatConvertOp::I32ToF32;
            } else return leaf;
            leaf.kind=LeafKind::FloatConversion;leaf.float_conversion={leaf.target,leaf.abi,op};
            leaf.status=LeafStatus::Ok;return leaf;
        }
        if(sig.parameter_count==2 && first.op==Opcode::Binary && (i32(result_type)||i64(result_type)) &&
           first.type==result_type && direct_parameter(program,body,sig,0,result_type) &&
           direct_parameter(program,body,sig,1,result_type) && temp(first.ops[0],0) &&
           temp(first.ops[1],1) && first.ops[2].is(ValueKind::None)) {
            const auto op=static_cast<lowir::BinaryOp>(first.sub);
            if(op==lowir::BinaryOp::Div || op==lowir::BinaryOp::Mod ||
               op==lowir::BinaryOp::UDiv || op==lowir::BinaryOp::UMod) {
                leaf.kind=LeafKind::Divide;
                leaf.division={leaf.target,leaf.abi,
                    (op==lowir::BinaryOp::Mod||op==lowir::BinaryOp::UMod)?DivideOp::Rem:DivideOp::Div,
                    i64(result_type)?std::uint8_t{64}:std::uint8_t{32},
                    op==lowir::BinaryOp::Div||op==lowir::BinaryOp::Mod};
                leaf.status=LeafStatus::Ok;return leaf;
            }
        }
    }

    if(direct_result(sig) && first.type==result_type && produced_type==result_type &&
       ret.extra_count==0 && ret.ops[1].is(ValueKind::None) && ret.ops[2].is(ValueKind::None)) {
        if(first.op==Opcode::Select && sig.parameter_count==3 &&
           (i32(result_type) || i64(result_type)) && !body.temps.empty()) {
            const auto condition=body.temps[0].type;
            if(!(i32(condition) || i64(condition)) ||
               !direct_parameter(program,body,sig,0,condition) ||
               !direct_parameter(program,body,sig,1,result_type) ||
               !direct_parameter(program,body,sig,2,result_type) ||
               !temp(first.ops[0],0) || !temp(first.ops[1],1) || !temp(first.ops[2],2)) return leaf;
            leaf.kind=LeafKind::Select;
            leaf.select={leaf.target,leaf.abi,i64(result_type)?std::uint8_t{64}:std::uint8_t{32},
                         i64(condition)?std::uint8_t{64}:std::uint8_t{32}};
            leaf.status=LeafStatus::Ok;
            return leaf;
        }
        if(first.op==Opcode::Binary && sig.parameter_count==2 &&
           (result_type.kind()==TypeKind::F32 || result_type.kind()==TypeKind::F64)) {
            FloatOp operation{};
            if(!float_operation(first.sub,operation) || !direct_parameter(program,body,sig,0,result_type) ||
               !direct_parameter(program,body,sig,1,result_type) ||
               !temp(first.ops[0],0) || !temp(first.ops[1],1) || !first.ops[2].is(ValueKind::None)) return leaf;
            leaf.kind=LeafKind::FloatBinary;
            leaf.floating={leaf.target,leaf.abi,operation,
                           result_type.kind()==TypeKind::F64?std::uint8_t{64}:std::uint8_t{32}};
            leaf.status=LeafStatus::Ok;
            return leaf;
        }
        if(first.op==Opcode::Binary && sig.parameter_count==1 &&
           (i32(result_type) || i64(result_type)) && direct_parameter(program,body,sig,0,result_type) &&
           temp(first.ops[0],0) && first.ops[2].is(ValueKind::None)) {
            ConstBinaryOp operation{};
            if(const_operation(first.sub,operation)) {
                std::uint64_t bits=0;
                if(!literal64(body,first.ops[1],bits)) return leaf;
                leaf.kind=LeafKind::ConstBinary;
                leaf.const_binary={leaf.target==Target::AArch64?ConstBinaryTarget::AArch64:ConstBinaryTarget::X86_64,
                    leaf.abi==Abi::AAPCS64?ConstBinaryAbi::AAPCS64:leaf.abi==Abi::Win64?ConstBinaryAbi::Win64:ConstBinaryAbi::SysV,
                    operation,i64(result_type)?std::uint8_t{64}:std::uint8_t{32},bits};
                leaf.status=LeafStatus::Ok;
                return leaf;
            }
        }
    }
    if(sig.parameter_count==1 && first.op==Opcode::Convert) {
        const auto source_type=convert_source_type(first);
        const auto& parameter=program.parameters[sig.first_parameter];
        if(body.temps.empty() || body.temps[0].type!=source_type ||
           parameter.type!=source_type || parameter.pass!=ir_model::PPM_DIRECT ||
           parameter.classes || parameter.object_bytes || sig.boundary.result_classes ||
           sig.boundary.this_return || sig.boundary.returns!=ir_model::CRM_DEFAULT ||
           first.type!=result_type || produced_type!=result_type ||
           !temp(first.ops[0],0) || !first.ops[1].is(ValueKind::None) ||
           !first.ops[2].is(ValueKind::None) || !ret.ops[1].is(ValueKind::None) ||
           !ret.ops[2].is(ValueKind::None) || ret.extra_count) return leaf;
        ConversionOp operation{};
        switch(static_cast<ConvertOp>(first.sub)) {
        case ConvertOp::SExt:
            if(!i32(source_type) || !i64(result_type)) return leaf;
            operation=ConversionOp::SignExtendI32ToI64; break;
        case ConvertOp::ZExt:
            if(!i32(source_type) || !i64(result_type)) return leaf;
            operation=ConversionOp::ZeroExtendI32ToI64; break;
        case ConvertOp::Trunc:
            if(!i64(source_type) || !i32(result_type)) return leaf;
            operation=ConversionOp::TruncateI64ToI32; break;
        default: return leaf;
        }
        leaf.kind=LeafKind::IntegerConversion;
        leaf.conversion={leaf.target,leaf.abi,operation};
        leaf.status=LeafStatus::Ok;
        return leaf;
    }
    if(sig.parameter_count==1) {
        const bool wide=i64(result_type);
        if((!wide && !i32(result_type)) || first.type!=result_type || produced_type!=result_type ||
           body.temps.empty() || body.temps[0].type!=result_type) return leaf;
        const auto& parameter=program.parameters[sig.first_parameter];
        // This leaf shape has exactly one direct integer argument and a
        // direct integer result. Hidden results and object boundaries keep
        // their original ABI lowering rather than borrowing this encoder.
        if(parameter.type!=result_type || parameter.pass!=ir_model::PPM_DIRECT ||
           parameter.classes || parameter.object_bytes || sig.boundary.result_classes ||
           sig.boundary.this_return || sig.boundary.returns!=ir_model::CRM_DEFAULT ||
           !temp(first.ops[0],0) || !first.ops[2].is(ValueKind::None) ||
           !ret.ops[1].is(ValueKind::None) || !ret.ops[2].is(ValueKind::None) || ret.extra_count) return leaf;
        cxc::gpu_compile::UnaryOp operation{};
        std::int32_t immediate=0;
        if(first.op==Opcode::Unary) {
            if(!first.ops[1].is(ValueKind::None)) return leaf;
            const auto unary = static_cast<lowir::UnaryOp>(first.sub);
            if(unary==lowir::UnaryOp::ByteSwap){
                leaf.kind=LeafKind::ByteSwap;
                leaf.byte_swap={leaf.target==Target::AArch64?cxc::gpu_compile::UnaryTarget::aarch64:cxc::gpu_compile::UnaryTarget::x86_64,
                    leaf.abi==Abi::AAPCS64?cxc::gpu_compile::UnaryAbi::aapcs64:leaf.abi==Abi::Win64?cxc::gpu_compile::UnaryAbi::win64:cxc::gpu_compile::UnaryAbi::sysv,
                    cxc::gpu_compile::ByteSwapOp::bswap,wide?std::uint8_t{64}:std::uint8_t{32}};
                leaf.status=LeafStatus::Ok;return leaf;
            }
            if (unary == lowir::UnaryOp::CountLeadingZeros || unary == lowir::UnaryOp::CountTrailingZeros) {
                leaf.kind = LeafKind::IntegerBitcount;
                leaf.bitcount = {
                    leaf.target==Target::AArch64?cxc::gpu_compile::UnaryTarget::aarch64:cxc::gpu_compile::UnaryTarget::x86_64,
                    leaf.abi==Abi::AAPCS64?cxc::gpu_compile::UnaryAbi::aapcs64:leaf.abi==Abi::Win64?cxc::gpu_compile::UnaryAbi::win64:cxc::gpu_compile::UnaryAbi::sysv,
                    unary == lowir::UnaryOp::CountLeadingZeros ? cxc::gpu_compile::IntegerBitcountOp::clz :
                                                               cxc::gpu_compile::IntegerBitcountOp::ctz,
                    wide?std::uint8_t{64}:std::uint8_t{32}};
                leaf.status = LeafStatus::Ok;
                return leaf;
            }
            switch(unary) {
                case lowir::UnaryOp::Neg: operation=cxc::gpu_compile::UnaryOp::neg; break;
                case lowir::UnaryOp::BitNot: operation=cxc::gpu_compile::UnaryOp::bit_not; break;
                default: return leaf;
            }
        } else if(first.op==Opcode::Binary) {
            switch(static_cast<lowir::BinaryOp>(first.sub)) {
                case lowir::BinaryOp::Shl: operation=cxc::gpu_compile::UnaryOp::shl; break;
                case lowir::BinaryOp::Shr: operation=cxc::gpu_compile::UnaryOp::ashr; break;
                case lowir::BinaryOp::UShr: operation=cxc::gpu_compile::UnaryOp::lshr; break;
                default: return leaf;
            }
            if(!shift_literal(body,first.ops[1],wide?64u:32u,immediate)) return leaf;
        } else return leaf;
        leaf.kind=wide?LeafKind::UnaryI64:LeafKind::UnaryI32;
        leaf.unary={leaf.target==Target::AArch64?cxc::gpu_compile::UnaryTarget::aarch64:cxc::gpu_compile::UnaryTarget::x86_64,
            leaf.abi==Abi::AAPCS64?cxc::gpu_compile::UnaryAbi::aapcs64:leaf.abi==Abi::Win64?cxc::gpu_compile::UnaryAbi::win64:cxc::gpu_compile::UnaryAbi::sysv,
            operation,immediate,wide?std::uint8_t{64}:std::uint8_t{32}};
        leaf.status=LeafStatus::Ok; return leaf;
    }
    if(sig.parameter_count!=2) return leaf;
    if(first.op==Opcode::Compare && i64(result_type) && i64(first.type) && i64(produced_type) &&
       first.type==result_type && produced_type==result_type) {
        cxc::gpu_compile::CompareOp operation{};
        if(!compare_operation(first.sub,operation)) return leaf;
        for(std::uint32_t i=0;i<2;++i) {
            const Type parameter_type=program.parameters[sig.first_parameter+i].type;
            if(i>=body.temps.size() || body.temps[i].type!=parameter_type || !integer64(parameter_type) ||
               parameter_type!=first.type) return leaf;
        }
        if(!temp(first.ops[0],0) || !temp(first.ops[1],1)) return leaf;
        leaf.kind=LeafKind::CompareI64;
        leaf.comparison={leaf.target==Target::AArch64?cxc::gpu_compile::CompareTarget::aarch64:cxc::gpu_compile::CompareTarget::x86_64,
            leaf.abi==Abi::AAPCS64?cxc::gpu_compile::CompareAbi::aapcs64:leaf.abi==Abi::Win64?cxc::gpu_compile::CompareAbi::win64:cxc::gpu_compile::CompareAbi::sysv,
            operation,64};
        leaf.status=LeafStatus::Ok; return leaf;
    }
    if(first.op==Opcode::Compare && i32(result_type) && i32(first.type) && i32(produced_type) &&
       first.type==result_type && produced_type==result_type) {
        cxc::gpu_compile::CompareOp operation{};
        if(!compare_operation(first.sub,operation)) return leaf;
        for(std::uint32_t i=0;i<2;++i) {
            const Type parameter_type=program.parameters[sig.first_parameter+i].type;
            if(i>=body.temps.size() || body.temps[i].type!=parameter_type || !i32(parameter_type) || parameter_type!=first.type) return leaf;
        }
        if(!temp(first.ops[0],0) || !temp(first.ops[1],1)) return leaf;
        leaf.kind=LeafKind::CompareI32;
        leaf.comparison={leaf.target==Target::AArch64?cxc::gpu_compile::CompareTarget::aarch64:cxc::gpu_compile::CompareTarget::x86_64,
            leaf.abi==Abi::AAPCS64?cxc::gpu_compile::CompareAbi::aapcs64:leaf.abi==Abi::Win64?cxc::gpu_compile::CompareAbi::win64:cxc::gpu_compile::CompareAbi::sysv,
            operation,32};
        leaf.status=LeafStatus::Ok; return leaf;
    }
    if(first.op!=Opcode::Binary) return leaf;
    const bool narrow=i32(result_type) && i32(first.type) && i32(produced_type) &&
                      first.type==result_type && produced_type==result_type;
    const bool wide=integer64(result_type) && integer64(first.type) && integer64(produced_type) &&
                    first.type==result_type && produced_type==result_type;
    if(!narrow && !wide) return leaf;
    for(std::uint32_t i=0;i<2;++i) {
        const Type parameter_type=program.parameters[sig.first_parameter+i].type;
        if(i>=body.temps.size() || body.temps[i].type!=parameter_type ||
           (narrow ? !i32(parameter_type) : !integer64(parameter_type)) || parameter_type!=result_type) return leaf;
    }
    if(!temp(first.ops[0],0) || !temp(first.ops[1],1)) return leaf;
    switch(static_cast<lowir::BinaryOp>(first.sub)) {
        case lowir::BinaryOp::Add: leaf.operation=BinaryOp::Add; break;
        case lowir::BinaryOp::Sub: leaf.operation=BinaryOp::Sub; break;
        case lowir::BinaryOp::And: leaf.operation=BinaryOp::And; break;
        case lowir::BinaryOp::Or: leaf.operation=BinaryOp::Or; break;
        case lowir::BinaryOp::Xor: leaf.operation=BinaryOp::Xor; break;
        case lowir::BinaryOp::Mul: leaf.operation=BinaryOp::Mul; break;
        case lowir::BinaryOp::Shl: leaf.operation=BinaryOp::Shl; break;
        case lowir::BinaryOp::Shr: leaf.operation=BinaryOp::Shr; break;
        case lowir::BinaryOp::UShr: leaf.operation=BinaryOp::UShr; break;
        default: return leaf;
    }
    leaf.kind=wide?LeafKind::BinaryI64:LeafKind::BinaryI32;
    leaf.status=LeafStatus::Ok; return leaf;
}
LeafCode encode_leaf_cpu(const LeafDescriptor& leaf) {
    LeafCode result; result.status=leaf.status;
    if(leaf.status!=LeafStatus::Ok) return result;
    switch(leaf.kind) {
    case LeafKind::ConstantI32:
        result.constant=cxc::gpu_compile::encode_return_u32(
            leaf.target==Target::AArch64?cxc::gpu_compile::ScalarTarget::aarch64:cxc::gpu_compile::ScalarTarget::x86_64,leaf.constant);
        break;
    case LeafKind::ConstantI64:
        result.constant=cxc::gpu_compile::encode_return_u64(
            leaf.target==Target::AArch64?cxc::gpu_compile::ScalarTarget::aarch64:cxc::gpu_compile::ScalarTarget::x86_64,leaf.constant64);
        break;
    case LeafKind::BinaryI32: result.binary=encode({leaf.target,leaf.abi,leaf.operation,32}); break;
    case LeafKind::BinaryI64: result.binary=encode({leaf.target,leaf.abi,leaf.operation,64}); break;
    case LeafKind::UnaryI32:
    case LeafKind::UnaryI64: result.unary=cxc::gpu_compile::encode_unary_cpu(leaf.unary); break;
    case LeafKind::IntegerCompareSelect: result.comparison=cxc::gpu_compile::encode_integer_compare_select(leaf.integer_compare_select); break;
    case LeafKind::Aarch64CompareFourArgs: result.comparison=cxc::gpu_compile::encode_aarch64_compare_four_args_cpu(leaf.aarch64_compare_four_args); break;
    case LeafKind::Aarch64CompareSelect: result.comparison=cxc::gpu_compile::encode_aarch64_compare_select_cpu(leaf.aarch64_compare_select); break;
    case LeafKind::CompareI32:
    case LeafKind::CompareI64: result.comparison=cxc::gpu_compile::encode_compare_cpu(leaf.comparison); break;
    case LeafKind::ConditionalI32: result.conditional=encode_conditional_cpu(leaf.conditional); break;
    case LeafKind::IntegerConversion: result.conversion=encode_conversion(leaf.conversion); break;
    case LeafKind::Identity: result.identity=encode_identity(leaf.identity); break;
    case LeafKind::FloatBinary: result.floating=encode_float_cpu(leaf.floating); break;
    case LeafKind::ConstBinary: result.const_binary=encode_const_binary(leaf.const_binary); break;
    case LeafKind::Select: result.select=encode_select_cpu(leaf.select); break;
    case LeafKind::FloatCompare: result.float_comparison=encode_float_compare_cpu(leaf.float_comparison); break;
    case LeafKind::Divide: result.division=encode_divide_cpu(leaf.division); break;
    case LeafKind::FloatUnary: result.float_unary=encode_float_unary_cpu(leaf.float_unary); break;
    case LeafKind::ConstCompare: result.constant_compare=cxc::gpu_compile::encode_compare_const_cpu(leaf.constant_compare); break;
    case LeafKind::FloatConversion: result.float_conversion=encode_float_convert_cpu(leaf.float_conversion); break;
    case LeafKind::IntegerExtrema: result.extrema=encode_integer_extrema_cpu(leaf.extrema); break;
    case LeafKind::FloatToInt: result.float_to_int=encode_float_to_int_cpu(leaf.float_to_int); break;
    case LeafKind::FloatSqrt: result.float_sqrt=encode_float_sqrt_cpu(leaf.float_sqrt); break;
    case LeafKind::Fma: result.fma=encode_fma_cpu(leaf.fma);break;
    case LeafKind::IntegerBlock: result.integer_block=encode_integer_block_cpu(leaf.integer_block);break;
    case LeafKind::CompoundInteger:result.compound_integer=encode_compound_integer_leaf(leaf.compound_integer);break;
    case LeafKind::ScalarLoad:result.scalar_load=encode_scalar_load_leaf(leaf.scalar_load);break;
    case LeafKind::ScalarStore:result.scalar_store=encode_scalar_store_leaf(leaf.scalar_store);break;
    case LeafKind::ByteSwap: result.byte_swap=cxc::gpu_compile::encode_byte_swap_cpu(leaf.byte_swap);break;
    case LeafKind::IntegerBitcount: result.bitcount=cxc::gpu_compile::encode_integer_bitcount_cpu(leaf.bitcount); break;
    }
    return result;
}
} // namespace gpu_compile

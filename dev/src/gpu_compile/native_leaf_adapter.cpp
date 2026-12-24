#include "native/object/gpu_leaf.h"
#include "lowir_leaf_codegen.hpp"

namespace native {
namespace {
using cxc::gpu_compile::Device;
using ::gpu_compile::LeafDescriptor;
using ::gpu_compile::LeafKind;
using ::gpu_compile::LeafStatus;

template<class Code>
void assign_bytes(LeafObjectCode& result,const Code& code) {
    result.bytes.assign(code.bytes,code.bytes+code.size);
}
bool encode_cpu(LeafObjectCode& result,const LeafDescriptor& leaf,::gpu_compile::ConditionalCode& conditional,::gpu_compile::IntegerBlockCode& integer_block) {
    auto code=::gpu_compile::encode_leaf_cpu(leaf);
    if(code.status!=LeafStatus::Ok) return false;
    switch(leaf.kind) {
    case LeafKind::IntegerBlock:
        if(code.integer_block.status!=::gpu_compile::Status::Ok)return false;
        integer_block=code.integer_block;assign_bytes(result,integer_block);break;
    case LeafKind::CompoundInteger:
        if(code.compound_integer.status!=::gpu_compile::Status::Ok)return false;
        assign_bytes(result,code.compound_integer);break;
    case LeafKind::ScalarLoad:
        if(code.scalar_load.status!=::gpu_compile::Status::Ok)return false;
        assign_bytes(result,code.scalar_load);break;
    case LeafKind::ScalarStore:
        if(code.scalar_store.status!=::gpu_compile::Status::Ok)return false;
        assign_bytes(result,code.scalar_store);break;
    case LeafKind::ConstantI32:
    case LeafKind::ConstantI64: assign_bytes(result,code.constant); break;
    case LeafKind::BinaryI32:
    case LeafKind::BinaryI64:
        if(code.binary.status!=::gpu_compile::Status::Ok) return false;
        assign_bytes(result,code.binary); break;
    case LeafKind::UnaryI32:
    case LeafKind::UnaryI64:
        if(code.unary.status!=cxc::gpu_compile::UnaryStatus::ok) return false;
        assign_bytes(result,code.unary); break;
    case LeafKind::IntegerCompareSelect:
    case LeafKind::Aarch64CompareFourArgs:
    case LeafKind::Aarch64CompareSelect:
    case LeafKind::CompareI32:
    case LeafKind::CompareI64:
        if(code.comparison.status!=cxc::gpu_compile::CompareStatus::ok) return false;
        assign_bytes(result,code.comparison); break;
    case LeafKind::IntegerConversion:
        if(code.conversion.status!=::gpu_compile::Status::Ok) return false;
        assign_bytes(result,code.conversion); break;
    case LeafKind::FloatCompare:
        if(code.float_comparison.status!=::gpu_compile::Status::Ok) return false;
        assign_bytes(result,code.float_comparison); break;
    case LeafKind::Divide:
        if(code.division.status!=::gpu_compile::Status::Ok) return false;
        assign_bytes(result,code.division); break;
    case LeafKind::FloatUnary:
        if(code.float_unary.status!=::gpu_compile::Status::Ok) return false;
        assign_bytes(result,code.float_unary); break;
    case LeafKind::ConstCompare:
        if(code.constant_compare.status!=cxc::gpu_compile::CompareStatus::ok) return false;
        assign_bytes(result,code.constant_compare); break;
    case LeafKind::FloatConversion:
        if(code.float_conversion.status!=::gpu_compile::Status::Ok) return false;
        assign_bytes(result,code.float_conversion); break;
    case LeafKind::FloatToInt:
        if(code.float_to_int.status!=::gpu_compile::Status::Ok) return false;
        assign_bytes(result,code.float_to_int); break;
    case LeafKind::Fma:
        if(code.fma.status!=::gpu_compile::Status::Ok)return false;
        assign_bytes(result,code.fma);break;
    case LeafKind::ByteSwap:
        if(code.byte_swap.status!=cxc::gpu_compile::UnaryStatus::ok)return false;
        assign_bytes(result,code.byte_swap);break;
    case LeafKind::FloatSqrt:
        if(code.float_sqrt.status!=::gpu_compile::Status::Ok) return false;
        assign_bytes(result,code.float_sqrt); break;
    case LeafKind::IntegerBitcount:
        if(code.bitcount.status!=cxc::gpu_compile::UnaryStatus::ok) return false;
        assign_bytes(result,code.bitcount); break;
    case LeafKind::IntegerExtrema:
        if(code.extrema.status!=::gpu_compile::Status::Ok) return false;
        assign_bytes(result,code.extrema); break;
    case LeafKind::Identity:
        if(code.identity.status!=::gpu_compile::Status::Ok) return false;
        assign_bytes(result,code.identity); break;
    case LeafKind::FloatBinary:
        if(code.floating.status!=::gpu_compile::Status::Ok) return false;
        assign_bytes(result,code.floating); break;
    case LeafKind::ConstBinary:
        if(code.const_binary.status!=::gpu_compile::ConstBinaryStatus::Ok) return false;
        assign_bytes(result,code.const_binary); break;
    case LeafKind::Select:
        if(code.select.status!=::gpu_compile::Status::Ok) return false;
        assign_bytes(result,code.select); break;
    case LeafKind::ConditionalI32:
        if(code.conditional.status!=::gpu_compile::Status::Ok) return false;
        conditional=code.conditional;
        assign_bytes(result,conditional); break;
    }
    return !result.bytes.empty();
}
bool encode_gpu(LeafObjectCode& result,const LeafDescriptor& leaf,::gpu_compile::ConditionalCode& conditional,::gpu_compile::IntegerBlockCode& integer_block) {
#if defined(CXC_GPU_CUDA)
    using namespace cxc::gpu_compile;
    switch(leaf.kind) {
    case LeafKind::IntegerBlock:{
        if(::gpu_compile::encode_integer_block_batch_cuda(&leaf.integer_block,&integer_block,1)!=::gpu_compile::Status::Ok ||
            integer_block.status!=::gpu_compile::Status::Ok)return false;
        assign_bytes(result,integer_block);break;
    }
    case LeafKind::CompoundInteger:{
        ::gpu_compile::Code code{};
        if(::gpu_compile::encode_compound_integer_leaf_batch_cuda(&leaf.compound_integer,&code,1)!=::gpu_compile::Status::Ok ||
            code.status!=::gpu_compile::Status::Ok)return false;
        assign_bytes(result,code);break;
    }
    case LeafKind::ScalarLoad:{
        ::gpu_compile::ScalarLoadLeafCode code{};
        if(::gpu_compile::encode_scalar_load_leaf_batch_cuda(&leaf.scalar_load,&code,1)!=::gpu_compile::Status::Ok ||
            code.status!=::gpu_compile::Status::Ok)return false;
        assign_bytes(result,code);break;
    }
    case LeafKind::ScalarStore:{
        ::gpu_compile::ScalarStoreLeafCode code{};
        if(::gpu_compile::encode_scalar_store_leaf_batch_cuda(&leaf.scalar_store,&code,1)!=::gpu_compile::Status::Ok ||
            code.status!=::gpu_compile::Status::Ok)return false;
        assign_bytes(result,code);break;
    }
    case LeafKind::ConstantI32: {
        std::string error;
        auto values=encode_return_batch_gpu({leaf.constant},leaf.target==::gpu_compile::Target::AArch64?ScalarTarget::aarch64:ScalarTarget::x86_64,error);
        if(values.size()!=1 || !error.empty()) { result.reason=std::move(error); return false; }
        assign_bytes(result,values.front()); break;
    }
    case LeafKind::ConstantI64: {
        std::string error;
        auto values=encode_return_u64_batch_gpu({leaf.constant64},leaf.target==::gpu_compile::Target::AArch64?ScalarTarget::aarch64:ScalarTarget::x86_64,error);
        if(values.size()!=1 || !error.empty()) { result.reason=std::move(error); return false; }
        assign_bytes(result,values.front()); break;
    }
    case LeafKind::BinaryI32:
    case LeafKind::BinaryI64: {
        const ::gpu_compile::IR input{leaf.target,leaf.abi,leaf.operation,leaf.kind==LeafKind::BinaryI64?std::uint8_t{64}:std::uint8_t{32}};
        ::gpu_compile::Code code{};
        if(::gpu_compile::encode_batch_cuda(&input,&code,1)!=::gpu_compile::Status::Ok || code.status!=::gpu_compile::Status::Ok) return false;
        assign_bytes(result,code); break;
    }
    case LeafKind::UnaryI32:
    case LeafKind::UnaryI64: {
        UnaryCode code;
        if(encode_unary_batch_cuda(&leaf.unary,&code,1)!=UnaryStatus::ok || code.status!=UnaryStatus::ok) return false;
        assign_bytes(result,code); break;
    }
    case LeafKind::IntegerCompareSelect: {
        CompareCode code;
        if(encode_integer_compare_select_batch_cuda(&leaf.integer_compare_select,&code,1)!=CompareStatus::ok ||
           code.status!=CompareStatus::ok) return false;
        assign_bytes(result,code); break;
    }
    case LeafKind::Aarch64CompareFourArgs: {
        auto batch=cxc::gpu_compile::encode_aarch64_compare_four_args_batch_cuda({leaf.aarch64_compare_four_args});
        if(!batch||batch.value.size()!=1||batch.value.front().status!=cxc::gpu_compile::CompareStatus::ok)return false;
        assign_bytes(result,batch.value.front());break;
    }
    case LeafKind::Aarch64CompareSelect: {
        auto batch=cxc::gpu_compile::encode_aarch64_compare_select_batch_cuda({leaf.aarch64_compare_select});
        if(!batch || batch.value.size()!=1 || batch.value.front().status!=cxc::gpu_compile::CompareStatus::ok) return false;
        assign_bytes(result,batch.value.front()); break;
    }
    case LeafKind::CompareI32:
    case LeafKind::CompareI64: {
        CompareCode code;
        if(encode_compare_batch_cuda(&leaf.comparison,&code,1)!=CompareStatus::ok || code.status!=CompareStatus::ok) return false;
        assign_bytes(result,code); break;
    }
    case LeafKind::IntegerConversion: {
        ::gpu_compile::ConversionCode code;
        if(::gpu_compile::encode_conversion_batch_cuda(&leaf.conversion,&code,1)!=::gpu_compile::Status::Ok ||
           code.status!=::gpu_compile::Status::Ok) return false;
        assign_bytes(result,code); break;
    }
    case LeafKind::FloatCompare: {
        ::gpu_compile::FloatCompareCode code{};
        if(::gpu_compile::encode_float_compare_batch_cuda(&leaf.float_comparison,&code,1)!=::gpu_compile::Status::Ok || code.status!=::gpu_compile::Status::Ok) return false;
        assign_bytes(result,code); break;
    }
    case LeafKind::Divide: {
        ::gpu_compile::Code code{};
        if(::gpu_compile::encode_divide_batch_cuda(&leaf.division,&code,1)!=::gpu_compile::Status::Ok || code.status!=::gpu_compile::Status::Ok) return false;
        assign_bytes(result,code); break;
    }
    case LeafKind::FloatUnary: {
        ::gpu_compile::Code code{};
        if(::gpu_compile::encode_float_unary_batch_cuda(&leaf.float_unary,&code,1)!=::gpu_compile::Status::Ok || code.status!=::gpu_compile::Status::Ok) return false;
        assign_bytes(result,code); break;
    }
    case LeafKind::ConstCompare: {
        cxc::gpu_compile::CompareConstCode code{};
        if(cxc::gpu_compile::encode_compare_const_batch_cuda(&leaf.constant_compare,&code,1)!=cxc::gpu_compile::CompareStatus::ok || code.status!=cxc::gpu_compile::CompareStatus::ok) return false;
        assign_bytes(result,code); break;
    }
    case LeafKind::FloatConversion: {
        ::gpu_compile::Code code{};
        if(::gpu_compile::encode_float_convert_batch_cuda(&leaf.float_conversion,&code,1)!=::gpu_compile::Status::Ok || code.status!=::gpu_compile::Status::Ok) return false;
        assign_bytes(result,code); break;
    }
    case LeafKind::FloatToInt: {
        ::gpu_compile::Code code{};
        if(::gpu_compile::encode_float_to_int_batch_cuda(&leaf.float_to_int,&code,1)!=::gpu_compile::Status::Ok || code.status!=::gpu_compile::Status::Ok) return false;
        assign_bytes(result,code); break;
    }
    case LeafKind::Fma:{
        ::gpu_compile::Code code{};
        if(::gpu_compile::encode_fma_batch_cuda(&leaf.fma,&code,1)!=::gpu_compile::Status::Ok||code.status!=::gpu_compile::Status::Ok)return false;
        assign_bytes(result,code);break;
    }
    case LeafKind::ByteSwap:{
        cxc::gpu_compile::ByteSwapCode code{};
        if(cxc::gpu_compile::encode_byte_swap_batch_cuda(&leaf.byte_swap,&code,1)!=cxc::gpu_compile::UnaryStatus::ok||
           code.status!=cxc::gpu_compile::UnaryStatus::ok)return false;
        assign_bytes(result,code);break;
    }
    case LeafKind::FloatSqrt: {
        ::gpu_compile::Code code{};
        if(::gpu_compile::encode_float_sqrt_batch_cuda(&leaf.float_sqrt,&code,1)!=::gpu_compile::Status::Ok || code.status!=::gpu_compile::Status::Ok) return false;
        assign_bytes(result,code); break;
    }
    case LeafKind::IntegerBitcount: {
        cxc::gpu_compile::IntegerBitcountCode code{};
        if(cxc::gpu_compile::encode_integer_bitcount_batch_cuda(&leaf.bitcount,&code,1)!=cxc::gpu_compile::UnaryStatus::ok || code.status!=cxc::gpu_compile::UnaryStatus::ok) return false;
        assign_bytes(result,code); break;
    }
    case LeafKind::IntegerExtrema: {
        ::gpu_compile::Code code{};
        if(::gpu_compile::encode_integer_extrema_batch_cuda(&leaf.extrema,&code,1)!=::gpu_compile::Status::Ok || code.status!=::gpu_compile::Status::Ok) return false;
        assign_bytes(result,code); break;
    }
    case LeafKind::Identity: {
        ::gpu_compile::IdentityCode code{};
        if(::gpu_compile::encode_identity_batch_cuda(&leaf.identity,&code,1)!=::gpu_compile::Status::Ok ||
           code.status!=::gpu_compile::Status::Ok) return false;
        assign_bytes(result,code); break;
    }
    case LeafKind::FloatBinary: {
        ::gpu_compile::Code code{};
        if(::gpu_compile::encode_float_batch_cuda(&leaf.floating,&code,1)!=::gpu_compile::Status::Ok ||
           code.status!=::gpu_compile::Status::Ok) return false;
        assign_bytes(result,code); break;
    }
    case LeafKind::ConstBinary: {
        ::gpu_compile::ConstBinaryCode code{};
        if(::gpu_compile::encode_const_binary_batch_cuda(&leaf.const_binary,&code,1)!=::gpu_compile::ConstBinaryStatus::Ok ||
           code.status!=::gpu_compile::ConstBinaryStatus::Ok) return false;
        assign_bytes(result,code); break;
    }
    case LeafKind::Select: {
        ::gpu_compile::SelectCode code{};
        if(::gpu_compile::encode_select_batch_cuda(&leaf.select,&code,1)!=::gpu_compile::Status::Ok ||
           code.status!=::gpu_compile::Status::Ok) return false;
        assign_bytes(result,code); break;
    }
    case LeafKind::ConditionalI32: {
        ::gpu_compile::ConditionalCode code;
        if(::gpu_compile::encode_conditional_batch_cuda(&leaf.conditional,&code,1)!=::gpu_compile::Status::Ok ||
           code.status!=::gpu_compile::Status::Ok) return false;
        conditional=code;
        assign_bytes(result,conditional); break;
    }
    }
    return !result.bytes.empty();
#else
    (void)leaf;
    (void)conditional;
    (void)integer_block;
    result.reason="CUDA leaf encoder was not built";
    return false;
#endif
}
}
LeafObjectCode generate_leaf_object_code(const lowir::Program& program,lowir::SymbolId symbol,
                                        Target selected_target,Device requested) {
    LeafObjectCode result; result.symbol=symbol;
    if(selected_target!=program.target) { result.reason="leaf target differs from program"; return result; }
    const auto leaf=::gpu_compile::describe_leaf(program,symbol);
    if(leaf.status!=LeafStatus::Ok) { result.reason="unsupported scalar leaf body or calling convention"; return result; }
    ::gpu_compile::ConditionalCode conditional;
    ::gpu_compile::IntegerBlockCode integer_block;
    if(requested!=Device::cpu && encode_gpu(result,leaf,conditional,integer_block)) result.used=Device::gpu;
    else {
        if(requested==Device::gpu) {
            result.state=LeafObjectState::DeviceError;
            if(result.reason.empty()) result.reason="CUDA leaf encoding failed";
            return result;
        }
        result.bytes.clear();
        if(!encode_cpu(result,leaf,conditional,integer_block)) { result.reason="unsupported CPU scalar encoding"; return result; }
        result.used=Device::cpu;
    }
    const auto& function=program.functions[program.symbols[symbol].detail];
    const auto& body=*function.body;
    auto location=[&](lowir::InstId id,std::uint32_t offset) {
        if(id==lowir::kNoId || id>=body.instructions.size()) return;
        const auto& inst=body.instructions[id];
        if(inst.location && inst.location<=body.locations.size()) {
            auto debug=body.location_of(inst);
            if(debug.present()) result.locations.push_back({offset,debug});
        }
    };
    if(leaf.kind==LeafKind::ConditionalI32) {
        const auto& sites=leaf.conditional_sites;
        result.lowir_instructions=sites.instruction_count;
        result.return_instructions=2;
        location(sites.branch,0);
        location(sites.true_value,conditional.true_value_offset);
        location(sites.true_return,sites.true_value==lowir::kNoId?
            conditional.true_value_offset:conditional.true_return_offset);
        location(sites.false_value,conditional.false_value_offset);
        location(sites.false_return,sites.false_value==lowir::kNoId?
            conditional.false_value_offset:conditional.false_return_offset);
    } else {
        const auto& block=body.blocks[body.layout.front()];
        result.lowir_instructions=0;
        for(auto id=block.first;id!=lowir::kNoId && id<body.instructions.size();id=body.instructions[id].next){
            ++result.lowir_instructions;if(id==block.last)break;
        }
        result.return_instructions=1;
        if(leaf.kind==LeafKind::IntegerBlock) {
            for(unsigned index=0;index<leaf.integer_block.instruction_count;++index)
                if(integer_block.offsets[index]!=0xffff)
                    location(leaf.integer_block_sites[index],integer_block.offsets[index]);
            location(block.last,integer_block.return_offset);
        } else location(block.first,0);
        if(leaf.kind==LeafKind::CompoundInteger) {
            const auto width=leaf.compound_integer.width;
            const auto first=leaf.compound_integer.first;
            const auto offset=leaf.target==::gpu_compile::Target::AArch64?8u:
                static_cast<unsigned>(width==64?3:2)+static_cast<unsigned>(first==::gpu_compile::BinaryOp::Mul?(width==64?4:3):(width==64?3:2));
            location(body.instructions[block.first].next,offset);
        } else if((leaf.kind==LeafKind::ScalarLoad || leaf.kind==LeafKind::ScalarStore) &&
            body.instructions[block.first].op==lowir::Opcode::Index)
            location(body.instructions[block.first].next,0);
        if(leaf.kind==LeafKind::Aarch64CompareSelect || leaf.kind==LeafKind::Aarch64CompareFourArgs) location(body.instructions[block.first].next,4);
        if(leaf.kind==LeafKind::IntegerCompareSelect) location(body.instructions[block.first].next,leaf.integer_compare_select.width==64?6u:4u);
        if(leaf.kind==LeafKind::IntegerExtrema) location(body.instructions[block.first].next,
            leaf.target==::gpu_compile::Target::AArch64?4u:leaf.extrema.width==64?6u:4u);
        if(block.first!=block.last && leaf.kind!=LeafKind::IntegerBlock) {
            const auto ret_bytes=::gpu_compile::Target::AArch64==leaf.target?4u:1u;
            if(result.bytes.size()>=ret_bytes) location(block.last,static_cast<std::uint32_t>(result.bytes.size()-ret_bytes));
        }
    }
    result.state=LeafObjectState::Ready;
    return result;
}
} // namespace native

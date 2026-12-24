#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "../lowir/program.h"
#include "binary_codegen.hpp"
#include "scalar_codegen.hpp"
#include "unary_codegen.hpp"
#include "compare_codegen.hpp"
#include "conditional_codegen.hpp"
#include "conversion_codegen.hpp"
#include "identity_codegen.hpp"
#include "float_codegen.hpp"
#include "const_binary_codegen.hpp"
#include "select_codegen.hpp"
#include "float_compare_codegen.hpp"
#include "divide_codegen.hpp"
#include "float_unary_codegen.hpp"
#include "compare_const_codegen.hpp"
#include "float_convert_codegen.hpp"
#include "integer_extrema_codegen.hpp"
#include "float_to_int_codegen.hpp"
#include "float_sqrt_codegen.hpp"
#include "integer_bitcount_codegen.hpp"
#include "fma_codegen.hpp"
#include "byte_swap_codegen.hpp"
#include "compound_integer_leaf.hpp"
#include "scalar_load_leaf_codegen.hpp"
#include "scalar_store_leaf_codegen.hpp"
#include "integer_block_codegen.hpp"
#include "aarch64_compare_select.hpp"
#include "aarch64_compare_four_args.hpp"
#include "integer_compare_select_codegen.hpp"

namespace gpu_compile {
enum class LeafKind : std::uint8_t { ConstantI32, ConstantI64, BinaryI32, BinaryI64, UnaryI32, CompareI32, CompareI64, UnaryI64, ConditionalI32, IntegerConversion, Identity, FloatBinary, ConstBinary, Select, FloatCompare, Divide, FloatUnary, ConstCompare, FloatConversion, IntegerExtrema, FloatToInt, FloatSqrt, IntegerBitcount, ByteSwap, Fma, CompoundInteger, ScalarLoad, ScalarStore, IntegerBlock, Aarch64CompareSelect, Aarch64CompareFourArgs, IntegerCompareSelect };
enum class LeafStatus : std::uint8_t { Ok, UnsupportedBody, UnsupportedAbi };
struct ConditionalSites {
    lowir::InstId branch=lowir::kNoId;
    lowir::InstId true_value=lowir::kNoId;
    lowir::InstId true_return=lowir::kNoId;
    lowir::InstId false_value=lowir::kNoId;
    lowir::InstId false_return=lowir::kNoId;
    std::uint32_t instruction_count=0;
};
struct LeafDescriptor {
    LeafStatus status=LeafStatus::UnsupportedBody;
    LeafKind kind=LeafKind::ConstantI32;
    lowir::SymbolId symbol=lowir::kNoId;
    Target target=Target::X86_64;
    Abi abi=Abi::SysV;
    std::uint32_t constant=0;
    std::uint64_t constant64=0;
    BinaryOp operation=BinaryOp::Add;
    cxc::gpu_compile::UnaryIR unary{};
    cxc::gpu_compile::CompareIR comparison{};
    cxc::gpu_compile::Aarch64CompareSelectIR aarch64_compare_select{};
    cxc::gpu_compile::Aarch64CompareFourArgsIR aarch64_compare_four_args{};
    cxc::gpu_compile::IntegerCompareSelectIR integer_compare_select{};
    ConditionalIR conditional{};
    ConditionalSites conditional_sites{};
    ConversionIR conversion{};
    IdentityIR identity{};
    FloatIR floating{};
    ConstBinaryIR const_binary{};
    SelectIR select{};
    FloatCompareIR float_comparison{};
    DivideIR division{};
    FloatUnaryIR float_unary{};
    cxc::gpu_compile::CompareConstIR constant_compare{};
    FloatConvertIR float_conversion{};
    IntegerExtremaIR extrema{};
    FloatToIntIR float_to_int{};
    FloatSqrtIR float_sqrt{};
    FmaIR fma{};
    CompoundIntegerLeafIR compound_integer{};
    ScalarLoadLeafIR scalar_load{};
    ScalarStoreLeafIR scalar_store{};
    IntegerBlockIR integer_block{};
    lowir::InstId integer_block_sites[32]{};
    cxc::gpu_compile::ByteSwapIR byte_swap{};
    cxc::gpu_compile::IntegerBitcountIR bitcount{};
};
LeafDescriptor describe_leaf(const lowir::Program&,lowir::SymbolId);
struct LeafCode {
    LeafStatus status=LeafStatus::UnsupportedBody;
    cxc::gpu_compile::EncodedFunction constant{};
    Code binary{Status::InvalidArgument,0,{0}};
    cxc::gpu_compile::UnaryCode unary{};
    cxc::gpu_compile::CompareCode comparison{};
    ConditionalCode conditional{};
    ConversionCode conversion{};
    IdentityCode identity{};
    Code floating{};
    ConstBinaryCode const_binary{};
    SelectCode select{};
    FloatCompareCode float_comparison{};
    Code division{};
    Code float_unary{};
    cxc::gpu_compile::CompareConstCode constant_compare{};
    Code float_conversion{};
    Code extrema{};
    Code float_to_int{};
    Code float_sqrt{};
    Code fma{};
    Code compound_integer{};
    ScalarLoadLeafCode scalar_load{};
    ScalarStoreLeafCode scalar_store{};
    IntegerBlockCode integer_block{};
    cxc::gpu_compile::ByteSwapCode byte_swap{};
    cxc::gpu_compile::IntegerBitcountCode bitcount{};
};
LeafCode encode_leaf_cpu(const LeafDescriptor&);
} // namespace gpu_compile

// SPDX-License-Identifier: Apache-2.0
#include "coff_leaf_codegen.hpp"
#include "native/object/coff_object.h"
#include <algorithm>

namespace cxc::gpu_compile {
namespace {
bool valid_symbol(const std::string& symbol) {
    const auto letter=[](unsigned char c) { return (c>='a'&&c<='z') || (c>='A'&&c<='Z') || c=='_'; };
    return !symbol.empty() && symbol.size()<=1024 && letter(symbol.front()) &&
        std::all_of(symbol.begin()+1,symbol.end(),[&](unsigned char c){return letter(c)||(c>='0'&&c<='9');});
}

Outcome<std::vector<std::uint8_t>> package_coff(
    const std::string& symbol, const std::uint8_t* bytes, std::size_t size, Device used) {
    Outcome<std::vector<std::uint8_t>> result;
    result.used=used;
    native::object::ObjectFile object;
    const auto section=object.add_section(".text",native::object::SectionKind::Text,16);
    auto& text=object.sections[section];
    text.bytes.assign(bytes,bytes+size);
    text.size=text.bytes.size();
    native::object::Symbol function{};
    function.name=object.add_string(symbol);
    function.section=section;
    function.size=text.size;
    function.binding=native::object::Binding::Global;
    function.type=native::object::SymbolType::Function;
    object.add_symbol(function);
    if(!native::object::encode_coff_object(object,result.value,result.error) && result.error.empty())
        result.error="COFF object output failed";
    return result;
}
}

Outcome<std::vector<std::uint8_t>> compile_coff_compare_select(
    const std::string& symbol, std::uint8_t width, CompareOp predicate,
    std::uint8_t arity, Device requested) {
    Outcome<std::vector<std::uint8_t>> result;
    if(!valid_symbol(symbol)) {
        result.error="Expected an ordinary C function identifier"; return result;
    }
    if((width!=32 && width!=64) || (arity!=3 && arity!=4) || predicate>CompareOp::uge) {
        result.error="Unsupported integer compare-select shape"; return result;
    }
    IntegerCompareSelectIR ir{CompareTarget::x86_64,CompareAbi::win64,predicate,width,arity};
    CompareCode code{};
    if(requested!=Device::cpu) {
#if defined(CXC_GPU_CUDA)
        if(encode_integer_compare_select_batch_cuda(&ir,&code,1)==CompareStatus::ok && code.status==CompareStatus::ok)
            result.used=Device::gpu;
        else if(requested==Device::gpu) { result.error="CUDA comparison encoding failed"; return result; }
#else
        if(requested==Device::gpu) { result.error="CUDA comparison encoding is unavailable"; return result; }
#endif
    }
    if(result.used==Device::cpu) code=encode_integer_compare_select(ir);
    if(code.status!=CompareStatus::ok || code.size==0) {
        result.error="Integer compare-select encoding failed"; return result;
    }
    return package_coff(symbol,code.bytes,code.size,result.used);
}

Outcome<std::vector<std::uint8_t>> compile_coff_integer_block(
    const std::string& symbol, const ::gpu_compile::IntegerBlockIR& input, Device requested) {
    Outcome<std::vector<std::uint8_t>> result;
    if(!valid_symbol(symbol)) {
        result.error="Expected an ordinary C function identifier"; return result;
    }
    // COFF output uses the Windows x64 ABI regardless of the source descriptor ABI.
    auto ir=input;
    ir.target=::gpu_compile::Target::X86_64;
    ir.abi=::gpu_compile::Abi::Win64;
    Device used=Device::cpu;
    const auto codes=::gpu_compile::encode_integer_block_batch({ir},requested,used,result.error);
    result.used=used;
    if(!result.error.empty()) return result;
    if(codes.size()!=1 || codes[0].status!=::gpu_compile::Status::Ok || codes[0].size==0) {
        result.error="Integer block encoding failed"; return result;
    }
    return package_coff(symbol,codes[0].bytes,codes[0].size,used);
}
}

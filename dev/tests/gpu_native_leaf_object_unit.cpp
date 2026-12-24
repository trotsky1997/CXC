#include "native/object/gpu_leaf.h"
#include "native/object/object_compiler.h"
#include "native/object/elf_object.h"
#include "native/object/macho_object.h"
#include "aarch64/backend.h"
#include "lowir/builder.h"
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {
using cxc::gpu_compile::Device;
template<class T> void require(const T& value) { if (!static_cast<bool>(value)) std::abort(); }
lowir::NameId name(lowir::Program& program,const char* value) {
    return program.names.intern(value,static_cast<uint32_t>(std::strlen(value)));
}
lowir::SymbolId function(lowir::Program& program,const char* spelling,unsigned parameters,
                         lowir::Type type=lowir::Type::scalar(lowir::TypeKind::I32)) {
    lowir::Signature signature{};
    signature.result=type;
    signature.first_parameter=program.parameters.size(); signature.parameter_count=parameters;
    for (unsigned i=0;i<parameters;++i) {
        lowir::Parameter parameter{}; parameter.name=name(program,i==0?"a":"b");
        parameter.type=type; program.parameters.push_back(parameter);
    }
    const auto symbol=program.symbol_for(name(program,spelling));
    program.declare_function(symbol,lowir::SymbolKind::FunctionDefinition,program.add_signature(signature));
    return symbol;
}
void constant_body(lowir::Program& program,lowir::SymbolId symbol,uint32_t value,bool locations=false) {
    lowir::FunctionBuilder builder(program,symbol);
    const auto block=builder.add_block(name(program,"entry")); builder.place_block(block); builder.set_insertion_block(block);
    if (locations) {
        const auto file=name(program,"leaf-source.c");
        program.functions[program.symbols[symbol].detail].location=lowir::DebugLocation{file,1,1,0};
        builder.set_current_location(lowir::DebugLocation{file,4,3,0});
    }
    builder.ret(lowir::Type::scalar(lowir::TypeKind::I32),builder.integer(value)); builder.finish();
}
const native::object::Symbol& object_function(const native::object::ObjectFile& object,const std::string& spelling) {
    for (std::size_t i=1;i<object.symbols.size();++i)
        if (object.symbols[i].type==native::object::SymbolType::Function && object.symbol_name(i)==spelling) return object.symbols[i];
    std::abort();
}
std::vector<uint8_t> function_bytes(const native::object::ObjectFile& object,const native::object::Symbol& function) {
    const auto& bytes=object.sections[function.section].bytes;
    require(function.value+function.size<=bytes.size());
    return std::vector<uint8_t>(bytes.begin()+function.value,bytes.begin()+function.value+function.size);
}
bool has_section(const native::object::ObjectFile& object,const char* spelling) {
    for (const auto& section:object.sections) if (std::strcmp(object.string(section.name),spelling)==0) return true;
    return false;
}

void unary64_body(lowir::Program& program,lowir::SymbolId symbol,bool shift,unsigned operation) {
    const auto type=lowir::Type::scalar(lowir::TypeKind::I64);
    lowir::FunctionBuilder builder(program,symbol);
    const auto block=builder.add_block(name(program,"entry"));
    builder.place_block(block); builder.set_insertion_block(block);
    const auto file=name(program,"unary-source.cpp");
    program.functions[program.symbols[symbol].detail].location=lowir::DebugLocation{file,1,1,0};
    builder.set_current_location(lowir::DebugLocation{file,7,3,0});
    lowir::TempId result=lowir::kNoId;
    if(shift) {
        result=builder.binary(static_cast<lowir::BinaryOp>(operation),type,lowir::Value::temp(0),
                              builder.integer(63),name(program,"result"));
    } else {
        auto instruction=lowir::make_instruction(lowir::Opcode::Unary,type);
        instruction.sub=static_cast<std::uint8_t>(operation);
        instruction.ops[0]=lowir::Value::temp(0);
        result=builder.append_value(instruction,type,name(program,"result"));
    }
    builder.set_current_location(lowir::DebugLocation{file,8,3,0});
    builder.ret(type,lowir::Value::temp(result)); builder.finish();
}

void integer_block_native_object() {
    lowir::Program program; program.target=native::Target::Linux;
    const auto type=lowir::Type::scalar(lowir::TypeKind::I64);
    const auto symbol=function(program,"integer_block",2,type);
    lowir::FunctionBuilder builder(program,symbol);
    const auto block=builder.add_block(name(program,"entry")); builder.place_block(block); builder.set_insertion_block(block);
    auto first=builder.binary(lowir::BinaryOp::Add,type,lowir::Value::temp(0),lowir::Value::temp(1),name(program,"first"));
    auto second=builder.binary(lowir::BinaryOp::Xor,type,lowir::Value::temp(first),lowir::Value::temp(1),name(program,"second"));
    auto third=builder.binary(lowir::BinaryOp::Sub,type,lowir::Value::temp(second),lowir::Value::temp(0),name(program,"third"));
    builder.ret(type,lowir::Value::temp(third));builder.finish();
    const auto encoded=native::generate_leaf_object_code(program,symbol,native::Target::Linux,Device::cpu);
    require(encoded.state==native::LeafObjectState::Ready && encoded.lowir_instructions==4);
    require((encoded.bytes==std::vector<uint8_t>{0x48,0x89,0xf8,0x48,0x01,0xf0,0x48,0x31,0xf0,0x48,0x29,0xf8,0xc3}));
    native::object::ObjectFile object; native::ObjectStats stats;std::string error;
    require(native::compile_object(program,object,error,&stats,native::EhModel::Host,0,false,native::Target::Linux,
        true,false,native::X86CodeOptions(),Device::automatic));
    require(stats.device_leaf_cpu+stats.device_leaf_gpu==1);
    require(function_bytes(object,object_function(object,"integer_block"))==encoded.bytes);
}
void unary64_native_objects() {
    struct Case {
        const char* spelling;
        bool shift;
        unsigned operation;
        std::vector<uint8_t> bytes;
    };
    const Case cases[]={
        {"negate64",false,static_cast<unsigned>(lowir::UnaryOp::Neg),
         {0x48,0x89,0xF8,0x48,0xF7,0xD8,0xC3}},
        {"invert64",false,static_cast<unsigned>(lowir::UnaryOp::BitNot),
         {0x48,0x89,0xF8,0x48,0xF7,0xD0,0xC3}},
        {"left64",true,static_cast<unsigned>(lowir::BinaryOp::Shl),
         {0x48,0x89,0xF8,0x48,0xC1,0xE0,0x3F,0xC3}},
        {"logical64",true,static_cast<unsigned>(lowir::BinaryOp::UShr),
         {0x48,0x89,0xF8,0x48,0xC1,0xE8,0x3F,0xC3}},
        {"arithmetic64",true,static_cast<unsigned>(lowir::BinaryOp::Shr),
         {0x48,0x89,0xF8,0x48,0xC1,0xF8,0x3F,0xC3}}
    };
    for(const auto& item:cases) {
        lowir::Program program;
        const auto symbol=function(program,item.spelling,1,lowir::Type::scalar(lowir::TypeKind::I64));
        unary64_body(program,symbol,item.shift,item.operation);
        program.symbols[symbol].metadata.binding=ir_model::SBM_WEAK;
        program.symbols[symbol].metadata.visibility=ir_model::SV_HIDDEN;
        const auto code=native::generate_leaf_object_code(program,symbol,program.target,Device::cpu);
        require(code.state==native::LeafObjectState::Ready && code.bytes==item.bytes);
        require(code.locations.size()==2 && code.locations[0].offset==0 &&
                code.locations[0].location.line==7 &&
                code.locations[1].offset==item.bytes.size()-1 &&
                code.locations[1].location.line==8);
        native::object::ObjectFile object; native::ObjectStats stats; std::string error;
        require(native::compile_object(program,object,error,&stats,native::EhModel::Host,0,false,
            native::Target::Linux,true,true,native::X86CodeOptions(),Device::automatic));
        const auto& encoded=object_function(object,item.spelling);
        require(function_bytes(object,encoded)==item.bytes);
        require(encoded.binding==native::object::Binding::Weak &&
                encoded.visibility==native::object::Visibility::Hidden && !object.groups.empty());
        require(has_section(object,".debug_line") && has_section(object,".eh_frame"));
        require(stats.device_leaf_cpu+stats.device_leaf_gpu==1 &&
                stats.device_leaf_fallbacks==stats.device_leaf_cpu);
    }
    {
        lowir::Program program; program.target=native::Target::AArch64Linux; program.explicit_target=true;
        const auto symbol=function(program,"arm_shift64",1,lowir::Type::scalar(lowir::TypeKind::I64));
        unary64_body(program,symbol,true,static_cast<unsigned>(lowir::BinaryOp::UShr));
        const std::vector<uint8_t> expected={0x00,0xFC,0x7F,0xD3,0xC0,0x03,0x5F,0xD6};
        const auto code=native::generate_leaf_object_code(program,symbol,program.target,Device::cpu);
        require(code.state==native::LeafObjectState::Ready && code.bytes==expected);
        require(code.locations.size()==2 && code.locations[1].offset==4 &&
                code.locations[0].location.line==7 && code.locations[1].location.line==8);
        native::object::ObjectFile object; aarch64::CompileStats stats;
        aarch64::compile_object(program,object,0,false,nullptr,true,false,false,false,false,false,true,
                               Device::automatic,&stats);
        const auto& encoded=object_function(object,"arm_shift64");
        require(encoded.size>=8 && has_section(object,".eh_frame"));
        require(object.architecture==target_model::Architecture::AArch64);
        require(stats.leaf_gpu+stats.leaf_fallback==1 && stats.leaves.size()==1);
        if(stats.leaf_gpu) {
            require(stats.leaves.front().emitted && stats.leaves.front().used==Device::gpu);
            require(function_bytes(object,encoded)==expected);
        } else {
            require(!stats.leaves.front().emitted && stats.leaves.front().used==Device::cpu);
            require(!stats.leaves.front().reason.empty());
        }
    }
}
}

static void extended_scalar_leaves() {
    using K=lowir::TypeKind;
    const auto integer_type=lowir::Type::scalar(K::I32);
    const auto floating_type=lowir::Type::scalar(K::F64);
    for(unsigned kind=0;kind<4;++kind) {
        lowir::Program program; program.target=native::Target::Linux;
        const auto type=kind==1?floating_type:integer_type;
        const unsigned count=kind==0?1:kind==1?2:kind==2?1:3;
        const auto symbol=function(program,"extended_leaf",count,type);
        lowir::FunctionBuilder builder(program,symbol);
        const auto block=builder.add_block(name(program,"entry"));
        builder.place_block(block); builder.set_insertion_block(block);
        lowir::Value result=lowir::Value::temp(0);
        if(kind==1 || kind==2) {
            auto rhs=kind==1?lowir::Value::temp(1):builder.integer(7);
            result=lowir::Value::temp(builder.binary(lowir::BinaryOp::Add,type,result,rhs,name(program,"sum")));
        } else if(kind==3) {
            auto select=lowir::make_instruction(lowir::Opcode::Select,type);
            select.ops[0]=lowir::Value::temp(0);
            select.ops[1]=lowir::Value::temp(1);
            select.ops[2]=lowir::Value::temp(2);
            result=lowir::Value::temp(builder.append_value(select,type,name(program,"choice")));
        }
        builder.ret(type,result); builder.finish();
        const auto code=native::generate_leaf_object_code(program,symbol,native::Target::Linux,Device::cpu);
        require(code.state==native::LeafObjectState::Ready);
        const std::vector<uint8_t> expected[]={
            {0x89,0xF8,0xC3},{0xF2,0x0F,0x58,0xC1,0xC3},
            {0x89,0xF8,0xB9,7,0,0,0,0x01,0xC8,0xC3},
            {0x89,0xF0,0x85,0xFF,0x0F,0x44,0xC2,0xC3}};
        require(code.bytes==expected[kind]);
    }
}

int main() {
    integer_block_native_object();
    extended_scalar_leaves();
    unary64_native_objects();
    {
        lowir::Program program; const auto symbol=function(program,"answer",0); constant_body(program,symbol,42,true);
        const auto generated=native::generate_leaf_object_code(program,symbol,native::Target::Linux,Device::cpu);
        require(generated.state==native::LeafObjectState::Ready && generated.symbol==symbol && generated.used==Device::cpu);
        require((generated.bytes==std::vector<uint8_t>{0xb8,42,0,0,0,0xc3}));
        require(generated.locations.size()==1 && generated.locations[0].offset==0 && generated.locations[0].location.line==4);
        program.symbols[symbol].metadata.object=name(program,"public_answer");
        program.symbols[symbol].metadata.binding=ir_model::SBM_WEAK;
        program.symbols[symbol].metadata.visibility=ir_model::SV_HIDDEN;
        native::ObjectStats stats; native::object::ObjectFile object; std::string error;
        require(native::compile_object(program,object,error,&stats,native::EhModel::Host,0,false,native::Target::Linux,
            true,true,native::X86CodeOptions(),Device::automatic));
        const auto& encoded=object_function(object,"public_answer");
        require((function_bytes(object,encoded)==std::vector<uint8_t>{0xb8,42,0,0,0,0xc3}));
        require(encoded.binding==native::object::Binding::Weak && encoded.visibility==native::object::Visibility::Hidden);
        require(!object.groups.empty() && has_section(object,".debug_line") && has_section(object,".eh_frame"));
        require(stats.device_leaf_cpu+stats.device_leaf_gpu==1);
        std::vector<uint8_t> elf; native::object::encode_elf_object(object,elf);
        require(elf.size()>64 && elf[0]==0x7f && elf[1]=='E' && elf[2]=='L' && elf[3]=='F');
    }
    {
        lowir::Program program; const auto symbol=function(program,"subtract",2);
        lowir::FunctionBuilder builder(program,symbol);
        const auto block=builder.add_block(name(program,"entry")); builder.place_block(block); builder.set_insertion_block(block);
        const auto value=builder.binary(lowir::BinaryOp::Sub,lowir::Type::scalar(lowir::TypeKind::I32),
            lowir::Value::temp(0),lowir::Value::temp(1),name(program,"result"));
        builder.ret(lowir::Type::scalar(lowir::TypeKind::I32),lowir::Value::temp(value)); builder.finish();
        const auto generated=native::generate_leaf_object_code(program,symbol,native::Target::Linux,Device::cpu);
        require(generated.state==native::LeafObjectState::Ready);
        require((generated.bytes==std::vector<uint8_t>{0x89,0xf8,0x29,0xf0,0xc3}));
        native::ObjectStats stats; native::object::ObjectFile object; std::string error;
        require(native::compile_object(program,object,error,&stats,native::EhModel::Host,0,false,native::Target::Linux,
            true,false,native::X86CodeOptions(),Device::automatic));
        require((function_bytes(object,object_function(object,"subtract"))==std::vector<uint8_t>{0x89,0xf8,0x29,0xf0,0xc3}));
    }
    {
        lowir::Program program; const auto symbol=function(program,"ordinary_cpu",0); constant_body(program,symbol,7);
        native::ObjectStats stats; native::object::ObjectFile object; std::string error;
        require(native::compile_object(program,object,error,&stats,native::EhModel::Host));
        require(stats.device_leaf_cpu==0 && stats.device_leaf_gpu==0 && stats.device_leaf_fallbacks==0);
        require(object_function(object,"ordinary_cpu").size>0);
    }
    {
        lowir::Program program; const auto symbol=function(program,"identity",1);
        lowir::FunctionBuilder builder(program,symbol); const auto block=builder.add_block(name(program,"entry"));
        builder.place_block(block); builder.set_insertion_block(block);
        builder.ret(lowir::Type::scalar(lowir::TypeKind::I32),lowir::Value::temp(0)); builder.finish();
        require(native::generate_leaf_object_code(program,symbol,native::Target::Linux,Device::automatic).state==native::LeafObjectState::Unsupported);
        native::ObjectStats stats; native::object::ObjectFile object; std::string error;
        require(native::compile_object(program,object,error,&stats,native::EhModel::Host,0,false,native::Target::Linux,
            true,false,native::X86CodeOptions(),Device::automatic));
        require(stats.device_leaf_fallbacks==1 && stats.device_leaf_cpu==0 && object_function(object,"identity").size>0);
    }
    {
        lowir::Program program; const auto symbol=function(program,"variables",0);
        lowir::FunctionBuilder builder(program,symbol); const auto slot=builder.add_slot(name(program,"local"),lowir::Type::scalar(lowir::TypeKind::I32));
        const auto block=builder.add_block(name(program,"entry")); builder.place_block(block); builder.set_insertion_block(block);
        builder.ret(lowir::Type::scalar(lowir::TypeKind::I32),builder.integer(1)); builder.finish();
        (void)slot;
        require(native::generate_leaf_object_code(program,symbol,native::Target::Linux,Device::automatic).state==native::LeafObjectState::Unsupported);
    }
    {
        lowir::Program program; program.target=native::Target::AArch64Linux;
        const auto symbol=function(program,"arm_cpu",0); constant_body(program,symbol,1);
        require(native::generate_leaf_object_code(program,symbol,native::Target::AArch64Linux,Device::automatic).state==native::LeafObjectState::Unsupported);
    }
    {
        lowir::Program program; program.target=native::Target::MacOS;
        const auto symbol=function(program,"darwin_answer",0); constant_body(program,symbol,9);
        native::ObjectStats stats; native::object::ObjectFile object; std::string error;
        require(native::compile_object(program,object,error,&stats,native::EhModel::Host,0,false,native::Target::MacOS,
            true,false,native::X86CodeOptions(),Device::automatic));
        std::vector<uint8_t> macho; require(native::object::encode_macho_object(object,macho,error));
        require(macho.size()>32 && macho[0]==0xcf && macho[1]==0xfa && macho[2]==0xed && macho[3]==0xfe);
        require(stats.device_leaf_cpu+stats.device_leaf_gpu==1);
    }
    if (!cxc::gpu_compile::gpu_backend_built()) {
        lowir::Program program; const auto symbol=function(program,"gpu_required",0); constant_body(program,symbol,1);
        native::ObjectStats stats; native::object::ObjectFile object; std::string error;
        require(!native::compile_object(program,object,error,&stats,native::EhModel::Host,0,false,native::Target::Linux,
            true,false,native::X86CodeOptions(),Device::gpu));
        require(error.find("GPU leaf backend unavailable")!=std::string::npos && object.sections.size()==1);
    }
#ifdef CXC_GPU_CUDA
    {
        lowir::Program program; const auto symbol=function(program,"actual_gpu",0); constant_body(program,symbol,123);
        native::ObjectStats stats; native::object::ObjectFile object; std::string error;
        require(native::compile_object(program,object,error,&stats,native::EhModel::Host,0,false,native::Target::Linux,
            true,false,native::X86CodeOptions(),Device::gpu));
        require(stats.device_leaf_gpu==1 && stats.device_leaf_cpu==0);
        require((function_bytes(object,object_function(object,"actual_gpu"))==std::vector<uint8_t>{0xb8,123,0,0,0,0xc3}));
    }
#endif
}

// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/coff_lowir_leaf.hpp"
#include "gpu_compile/coff_leaf_codegen.hpp"
#include "native/object/coff_object.h"
#include "lowir/text_reader.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

using namespace cxc::gpu_compile;

namespace {
const char lowir_source[] = R"lowir(
function @cx_coff_choose(%a : i32, %b : i32, %c : i32, %d : i32) -> i32 {
  block ^entry:
    %condition = cmp lt i32 %a, %b
    %value = select i32 %condition, %c, %d
    return i32 %value
}
function @cx_coff_choose_u64(%a : i64, %b : i64, %c : i64, %d : i64) -> i64 {
  block ^entry:
    %condition = cmp uge i64 %a, %b
    %value = select i64 %condition, %c, %d
    return i64 %value
}
function @cx_coff_integer_block(%a : i32, %b : i32, %c : i32, %d : i32) -> i32 {
  block ^entry:
    %sum = binary add nowrap i32 %a, %b
    %product = binary mul nowrap i32 %sum, %c
    %value = binary xor i32 %product, %d
    return i32 %value
}
function @ordinary_identity(%a : i32) -> i32 {
  block ^entry:
    return i32 %a
}
)lowir";

lowir::SymbolId symbol(const lowir::Program& program, const char* name) {
    return program.find_symbol(program.names.find(name, static_cast<unsigned>(std::strlen(name))));
}

void write_object(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes) {
    std::ofstream out(path,std::ios::binary|std::ios::trunc);
    assert(out);
    out.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
    out.close();
    assert(out);
}
}

int main(int argc,char** argv) {
    lowir::Program program;
    std::string error;
    const bool parsed=lowir::read_program_text(program,lowir_source,"ordinary-leaf.lowir",error);
    if(!parsed)std::fprintf(stderr,"%s\n",error.c_str());
    assert(parsed);
    const auto first_id=symbol(program,"cx_coff_choose");
    const auto second_id=symbol(program,"cx_coff_choose_u64");
    const auto block_id=symbol(program,"cx_coff_integer_block");
    const auto first=compile_coff_lowir_leaf(program,first_id,Device::cpu);
    const auto second=compile_coff_lowir_leaf(program,second_id,Device::automatic);
    const auto block=compile_coff_lowir_leaf(program,block_id,Device::automatic);
    assert(first && second && block);
    const Outcome<std::vector<std::uint8_t>>* objects[]={&first,&second,&block};
    const char* names[]={"cx_coff_choose","cx_coff_choose_u64","cx_coff_integer_block"};
    for(unsigned i=0;i<3;++i) {
        native::object::ObjectFile decoded;
        assert(native::object::decode_coff_object(objects[i]->value,decoded,error));
        assert(decoded.sections.size()==2 && decoded.sections[1].kind==native::object::SectionKind::Text);
        assert(decoded.symbols.size()==2);
        assert(std::string(decoded.symbol_name(1))==names[i]);
    }
    assert(!compile_coff_lowir_leaf(program,symbol(program,"ordinary_identity"),Device::cpu));
    assert(!compile_coff_lowir_leaf(program,lowir::kNoId,Device::cpu));
    if(!gpu_backend_built()) {
        assert(!compile_coff_lowir_leaf(program,first_id,Device::gpu));
        assert(!compile_coff_lowir_leaf(program,block_id,Device::gpu));
    }
    program.symbols[first_id].metadata.binding=ir_model::SBM_INTERNAL;
    assert(!compile_coff_lowir_leaf(program,first_id,Device::cpu));
    program.symbols[block_id].metadata.binding=ir_model::SBM_INTERNAL;
    assert(!compile_coff_lowir_leaf(program,block_id,Device::cpu));
    if(argc==2) {
        const auto directory=std::filesystem::u8path(argv[1]);
        write_object(directory/"compare-select-32.obj",first.value);
        write_object(directory/"compare-select-64.obj",second.value);
        write_object(directory/"integer-block.obj",block.value);
    } else assert(argc==1);
    return 0;
}

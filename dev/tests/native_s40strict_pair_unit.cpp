// SPDX-License-Identifier: Apache-2.0
// Pass the actual O0 "-S -emit-lowir" output from
// tests/fixtures/native_s40strict/pair.cpp (-Isrc, Linux x86-64).
// This directly exercises selection, ABI, machine and ELF production passes.
// It cannot discharge the independent source or Strict LowIR validators.
// Invalid variants remain in memory. Only the positive objects are encoded.
#include "lowir/text_reader.h"
#include "native/object/object_compiler.h"
#include "native/object/elf_object.h"
#include <cstdio>
#include <stdexcept>
#include <string>

namespace {
using namespace native;
using namespace native::object;
using lowir::TypeKind;

void require(bool ok,const char* message) {
    if(!ok)throw std::runtime_error(message);
}
void read(lowir::Program& program,const char* path) {
    std::string error;
    if(!lowir::read_program_files(program,{path},error))throw std::runtime_error(error);
}
void check_selected(lowir::Program& program,EhModel model) {
    Selector selector(program);
    selector.set_target(Target::Linux);
    selector.set_eh_model(model);
    unsigned refused=0;
    for(uint32_t symbol=0;symbol<program.symbols.size();++symbol) {
        const auto& s=program.symbols[symbol];
        if(s.kind!=lowir::SymbolKind::FunctionDefinition)continue;
        Function mir;
        mir.record_abi_calls=true;
        selector.select(symbol,mir);
        auto check=[&] {return ValidateNativeStrictAbi(program,symbol,mir);};
        auto refused_change=[&](auto& field,auto value) {
            auto saved=field;
            field=value;
            const auto result=check();
            field=saved;
            require(!result.supported()&&result.transfers.owner==UINT32_MAX,"admitted bad selected ABI");
            ++refused;
        };
        const auto proof=check();
        require(proof.supported()&&proof.transfers.owner==symbol,"positive selected ABI");
        if(mir.params.size()==3&&mir.abi_calls.empty()) {
            require(mir.parts.size()==6&&mir.parts[4].reg==R8&&mir.parts[5].reg==R9,
                    "third pair must use the last two GPRs");
            auto& sig=program.signatures[program.functions[s.detail].signature];
            auto saved=sig;
            const auto param=program.parameters[sig.first_parameter];
            sig.first_parameter=static_cast<uint32_t>(program.parameters.size());
            sig.parameter_count=4;
            for(unsigned n=0;n<4;++n)program.parameters.push_back(param);
            const auto exhaustion=check();
            program.parameters.resize(sig.first_parameter);sig=saved;
            require(!exhaustion.supported()&&exhaustion.unsupported.find("register exhaustion")!=std::string::npos,
                    "do not split an aggregate over a register and the stack");
            ++refused;
        }
        if(!mir.return_type.is_object()||mir.abi_calls.empty())continue;
        require(mir.params.size()==1&&mir.parts.size()==2&&mir.return_part_count==2&&
                proof.transfers.calls.size()==1&&proof.transfers.pairs.size()==5,"missing replay facts");
        auto& sig=program.signatures[program.functions[s.detail].signature];
        auto& param=program.parameters[sig.first_parameter];
        const auto i=proof.transfers.calls.front().instruction;
        require(i>=2&&i+2<mir.insts.size(),"missing calling sequence");
        refused_change(param.classes,0); // no implicit classifier
        refused_change(param.classes,unsigned(ir_model::OC_STATED)|ir_model::EB_SSE|(ir_model::EB_SSE<<2));
        refused_change(param.pass,ir_model::PPM_BY_ADDRESS);
        refused_change(param.type,lowir::Type::object(16,2));
        refused_change(sig.boundary.result_classes,ir_model::OC_STATED|ir_model::OC_MEMORY);
        refused_change(mir.parts[1].reg,RDX);
        refused_change(mir.parts[1].stack,16);
        refused_change(mir.parts[1].type,TypeKind::U32);
        refused_change(mir.params[0].part_count,1);
        refused_change(mir.return_parts[1].reg,RAX);
        refused_change(mir.insts[1].ops[0].disp,mir.insts[0].ops[0].disp);
        refused_change(mir.abi_calls[0].return_part_count,1);
        refused_change(mir.insts[i].aux,reg_bit(RDI));
        refused_change(mir.insts[i].sub,pack_narrow_arguments(reg_bit(RSI)));
        refused_change(mir.insts[i-1].ops[0].reg,RDI);
        refused_change(mir.insts[i+2].ops[1].reg,RAX);
        refused_change(mir.insts[mir.insts.size()-2].ops[0].reg,RAX);
        require(check().supported(),"restored selected ABI");
    }
    require(refused==18,"selected negative controls not exercised");
}

void verify(const char* path,EhModel model) {
    lowir::Program program;
    read(program,path);
    check_selected(program,model);
    std::string error;
    ObjectFile object;
    ObjectStats stats;
    stats.strict_machine=true;
    if(!compile_object(program,object,error,&stats,model))throw std::runtime_error(error);
    const auto& ranges=stats.retained_machine_ranges;
    auto check=[&] {return ValidateNativeStrictMachine(object,ranges);};
    const auto proof=check();
    require(proof.supported()&&proof.functions==6&&proof.transfer_plan_checks==6&&
            proof.direct_transfer_checks==3&&proof.pair_entries==12&&proof.pair_arguments==6&&
            proof.pair_results==2&&proof.pair_returns==3&&proof.pair_copies==2,"incomplete physical pairs");
    require(stats.abi_parameter_checks==18&&stats.abi_register_arguments==18&&!stats.abi_stack_arguments,
            "incorrect logical parameter accounting");
    lowir::Program ordinary;
    read(ordinary,path);
    ObjectFile baseline;
    if(!compile_object(ordinary,baseline,error,nullptr,model))throw std::runtime_error(error);
    std::vector<uint8_t> encoded,control;
    encode_elf_object(object,encoded);
    encode_elf_object(baseline,control);
    require(!encoded.empty()&&encoded==control,"Strict observation changed ELF bytes");

    // Mutate actual x86 operands of preserve/replay in place. Each mutated
    // register is individually a valid x86 register, but the pair is wrong.
    const bool host=model==EhModel::Host;
    unsigned refused=0;
    for(const auto& range:ranges) {
        const auto& plan=range.transfers;
        if(plan.pairs.size()!=5||plan.pairs.back().kind!=NativeStrictPairKind::Return)continue;
        auto& code=object.sections[range.section].bytes;
        auto reject=[&](uint64_t offset,uint8_t mask) {
            require(offset<range.size,"negative control outside function");
            auto& byte=code[range.offset+offset];
            byte^=mask;
            const auto result=check();
            byte^=mask;
            if(result.supported())std::fprintf(stderr,"unexpectedly accepted model=%d offset=%llu mask=%u byte=%02x\n",int(model),static_cast<unsigned long long>(offset),mask,byte);
            require(!result.supported(),"accepted an altered machine pair");
            ++refused;
        };
        const unsigned prologue=host?4:8;
        reject(prologue-1,16);                       // actual stack reserve
        reject(prologue+2,8);                       // first argument register
        reject(prologue+(host?5:4)+2,8);            // upper argument register
        reject(prologue+(host?10:8)+2,8);           // unproved XMM scratch
        const auto& reloc=object.sections[range.section].relocations;
        for(const auto& site:reloc)if(site.offset>range.offset&&site.offset<range.offset+range.size) {
            const auto call=site.offset-range.offset-1;
            require(code[range.offset+call]==0xe8,"missing selected call");
            reject(call-(host?5:4)+2,8);            // outgoing upper word
            reject(call+5+(host?5:4)+2,8);          // RDX result store
            reject(call+5+(host?15:12)+2,8);        // RDX return load
        }
    }
    require(refused==7&&check().supported(),"physical controls not exercised or restored");
    std::printf("S40STRICT_PAIR_%s entries=12 arguments=6 results=2 returns=3 copies=2 "
                "abi-refusals=18 machine-refusals=7 equal-elf=%zu\n",host?"HOST":"COURSE",encoded.size());
}
}
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    verify(argv[1],native::EhModel::Course);
    verify(argv[1],native::EhModel::Host);
}

// SPDX-License-Identifier: Apache-2.0
// Arguments are the real -S -emit-lowir and -c products of
// src/preprocess/expr/pp_arithmetic.cpp (-O0 -Isrc, Linux Course x64).
// This exercises physical selection and readback. The numeric contracts
// below are fixture expectations, NOT source or lifetime certificates.
#include "lowir/text_reader.h"
#include "native/object/object_compiler.h"
#include "native/object/elf_object.h"
#include <cstdio>
#include <stdexcept>
#include <string>

namespace {
using namespace native;
using namespace native::object;
using Role=NativeStrictArithmeticRole;
using U32=uint32_t;

void require(bool ok,const char* message) {
    if(!ok)throw std::runtime_error(message);
}

NativeStrictArithmeticAbi fixture(const lowir::Program& p) {
    NativeStrictArithmeticAbi a;
    for(U32 id=0;id<p.symbols.size();++id) {
        auto& s=p.symbols[id];
        if(s.kind!=lowir::SymbolKind::FunctionDefinition)continue;
        std::string name=p.spelling(s.name);
        if(name=="PPValue__PPValue__aggregate")a.functions.push_back({id,Role::Aggregate});
        else if(name=="_GLOBAL__N_1__Divide")a.functions.push_back({id,Role::WordOutput,4});
        else if(name=="_GLOBAL__N_1__Shift")a.functions.push_back({id,Role::PairOutput,0,1,2});
        else if(name=="ApplyPPUnary"||name=="ApplyPPBinary")a.functions.push_back({id,Role::PairOutput});
        else if(name=="_GLOBAL__N_1__SignedProductFits")a.functions.push_back({id,Role::Value,1});
        else a.functions.push_back({id,Role::Value});
    }
    require(a.functions.size()==11,"expected ten definitions and one aggregate initializer");
    return a;
}

unsigned selection(lowir::Program& p,NativeStrictArithmeticAbi& audit) {
    Selector select(p);
    select.set_target(Target::Linux);
    select.set_eh_model(EhModel::Course);
    unsigned negatives=0,divs=0,shifts=0,tables=0,refs=0,aggregates=0;
    for(auto& owner:audit.functions) {
        const U32 id=owner.symbol;
        auto& s=p.symbols[id];
        auto& sig=p.signatures[p.functions[s.detail].signature];
        Function mir;
        mir.record_abi_calls=true;
        select.select(id,mir);
        auto verify=[&]{return ValidateNativeStrictAbi(p,id,mir,nullptr,nullptr,nullptr,&audit);};
        auto change=[&](auto& field,auto bad) {
            auto old=field;
            field=bad;
            auto result=verify();
            field=old;
            require(!result.supported()&&result.transfers.owner==UINT32_MAX,"accepted altered arithmetic MIR");
            ++negatives;
        };
        const auto proof=verify();
        require(proof.supported()&&proof.transfers.arithmetic&&proof.transfers.owner==id,"positive arithmetic ABI");
        change(owner.symbol,lowir::kNoId);
        change(owner.divisions,owner.divisions+1);
        for(auto& call:mir.abi_calls) {
            change(call.lowir_instruction,lowir::kNoId);
            change(call.argument_mask,0u);
        }
        if(owner.role==Role::Aggregate) {
            auto& receiver=p.parameters[sig.first_parameter];
            change(receiver.object_bytes,8u);
            change(receiver.pass,ir_model::PPM_BY_ADDRESS);
            change(s.metadata.binding,ir_model::SBM_STRONG);
            change(mir.insts[0].ops[1].reg,RDX);
            change(mir.insts[1].ops[0].disp,9);
            change(mir.insts[1].type,lowir::TypeKind::I64);
            ++aggregates;
        }
        if(owner.role==Role::PairOutput||owner.role==Role::WordOutput) {
            require(!ValidateNativeStrictAbi(p,id,mir).supported(),"unscoped by-address extension");
            auto& output=p.parameters[sig.first_parameter+sig.parameter_count-1];
            change(output.object_bytes,output.object_bytes==16?8u:16u);
            change(output.pass,ir_model::PPM_DIRECT);
            change(mir.parts.back().reg,RAX);
            change(owner.role,Role::Value);
            change(mir.preserve_mask,0u);
            ++refs;
        }
        for(U32 n=0;n<mir.insts.size();++n) {
            auto& i=mir.insts[n];
            if(i.op==Op::CopyBytes&&i.ops[0].is_reg()) {
                change(i.aux,8u);
                change(i.ops[0].reg,RAX);
                if(i.ops[1].is_reg())change(i.ops[1].reg,RAX);
            } else if(i.op==Op::Store&&i.ops[0].reg!=kFrame)
                change(i.ops[0].disp,4);
            else if(i.op==Op::Div) {
                require(n>0,"no selected dividend preparation");
                change(mir.insts[n-1].ops[1].imm,1);
                change(i.ops[0].reg,RDX);
                ++divs;
            } else if(i.op==Op::Shl||i.op==Op::Shr) {
                change(i.ops[1].reg,RDX);
                change(i.op,i.op==Op::Shl?Op::Shr:Op::Shl);
                ++shifts;
            } else if(i.op==Op::JumpTable) {
                require(n>1&&i.aux2>1,"missing actual switch check");
                change(i.aux2,i.aux2-1);
                change(i.aux,UINT32_MAX);
                change(mir.jump_targets[i.aux],UINT32_MAX);
                change(mir.insts[n-1].sub,CC_AE);
                change(mir.insts[n-2].ops[1].imm,i.aux2);
                ++tables;
            }
        }
        require(verify().supported(),"restored ABI failed");
    }
    require(divs==5&&shifts==3&&tables==2&&refs==4&&aggregates==1,"missing MIR negative controls");
    return negatives;
}

void test(const char* low,const char* elf) {
    lowir::Program p;
    std::string error;
    if(!lowir::read_program_files(p,{low},error))throw std::runtime_error(error);
    auto audit=fixture(p);
    const unsigned selected=selection(p,audit);
    std::unordered_set<U32> divs;
    for(const auto& f:audit.functions)if(f.divisions)divs.insert(f.symbol);
    ObjectStats stats;
    stats.strict_machine=true;
    stats.arithmetic_abi=&audit;
    ObjectFile object;
    if(!compile_object(p,object,error,&stats,EhModel::Course))throw std::runtime_error(error);
    auto& ranges=stats.retained_machine_ranges;
    auto verify=[&]{return ValidateNativeStrictMachine(object,ranges,&divs);};
    const auto proof=verify();
    if(!proof.supported())throw std::runtime_error(proof.unsupported);
    require(ranges.size()==11&&stats.abi_functions==11&&stats.abi_calls==25&&
            stats.abi_parameter_checks==stats.abi_register_arguments&&!stats.abi_stack_arguments&&
            proof.functions==11&&proof.arithmetic_functions==11&&proof.transfer_plan_checks==11&&
            proof.direct_transfer_checks==25,"incomplete arithmetic physical coverage");
    require(proof.aggregate_entries==1&&proof.aggregate_calls==3&&proof.word_outputs==1&&
            proof.pair_outputs==3&&proof.output_copies==12&&proof.output_stores==15&&
            proof.pair_entries==6&&proof.pair_arguments==4&&proof.pair_results==9&&
            proof.pair_returns==1&&proof.pair_copies==4,"missing output or aggregate evidence");
    require(proof.unsigned_divisions==5&&proof.left_shifts==1&&proof.right_shifts==2&&
            proof.jump_tables==2&&proof.table_entries==40,"missing shift, division or table proof");
    std::vector<uint8_t> encoded,ordinary;
    encode_elf_object(object,encoded);
    if(!read_object_bytes(elf,ordinary,error))throw std::runtime_error(error);
    require(!encoded.empty()&&encoded==ordinary,"machine observation changed real source ELF");
    require(!ValidateNativeStrictMachine(object,ranges).supported(),"missing division owners");
    divs.insert(UINT32_MAX);
    require(!verify().supported(),"extra division owner");
    divs.erase(UINT32_MAX);
    unsigned negatives=0,bytes=0,relocations=0;
    auto refuse=[&] {
        require(!verify().supported(),"accepted modified machine evidence");
        ++negatives;
    };
    for(auto& range:ranges) {
        auto& plan=range.transfers;
        auto& symbol=object.symbols[range.object_symbol];
        auto binding=symbol.binding;
        symbol.binding=Binding::Weak;refuse();symbol.binding=binding;
        const auto name=symbol.name;
        symbol.name=0;refuse();symbol.name=name;
        auto saved=plan.arithmetic;
        plan.arithmetic.reset();refuse();plan.arithmetic=saved;
        for(auto& call:plan.calls) {
            auto id=call.lowir_instruction;
            require(id!=lowir::kNoId,"missing matched LowIR call id");
            call.lowir_instruction=lowir::kNoId;refuse();call.lowir_instruction=id;
        }
        for(auto& pair:plan.pairs) {
            pair.home-=8;refuse();pair.home+=8;
        }
        // Includes branch displacements, all jump-table elements and their
        // alignment bytes. Each bit flip is local to this process.
        auto& code=object.sections[range.section].bytes;
        for(uint64_t n=0;n<range.size;++n) {
            auto& b=code[range.offset+n];
            b^=1;refuse();b^=1;
            ++bytes;
        }
    }
    for(auto& section:object.sections)if(section.kind==SectionKind::Text)
        for(auto& r:section.relocations) {
            const auto sym=r.symbol;
            r.symbol=sym==ranges[0].object_symbol?ranges[1].object_symbol:ranges[0].object_symbol;
            refuse();r.symbol=sym;
            r.type=R_X86_64_PC32;refuse();r.type=R_X86_64_PLT32;
            ++relocations;
        }
    require(bytes==proof.code_bytes+4*proof.table_entries+proof.table_padding_bytes&&
            relocations==25&&verify().supported(),"missing physical controls or recovery");
    std::printf("S40STRICT_ARITHMETIC functions=%zu calls=%zu parameters=%llu abiReturns=%llu "
        "instructions=%zu branches=%zu transfers=%zu bytes=%zu entries=%zu padding=%zu "
        "MIR-refused=%u physical-refused=%u ELF=%zu\n",
        proof.functions,proof.direct_transfer_checks,static_cast<unsigned long long>(stats.abi_parameter_checks),
        static_cast<unsigned long long>(stats.abi_return_checks),proof.instructions,proof.branch_checks,
        proof.transfer_plan_checks,proof.code_bytes,proof.table_entries,proof.table_padding_bytes,
        selected,negatives+2,encoded.size());
}
}
int main(int argc,char** argv) {
    if(argc!=3)return 2;
    test(argv[1],argv[2]);
}

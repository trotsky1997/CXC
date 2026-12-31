// SPDX-License-Identifier: Apache-2.0
// Arguments are the real -S -emit-lowir and -c products of
// src/types/fundamental_type.cpp (-O0 -Isrc, Linux Course x64).
// This exercises physical selection and readback. The byte roles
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

NativeStrictArithmeticAbi fixture(lowir::Program& p) {
    NativeStrictArithmeticAbi audit;
    audit.byte_domain=true;
    for(U32 id=0;id<p.symbols.size();++id) {
        const auto& s=p.symbols[id];
        if(s.kind!=lowir::SymbolKind::FunctionDefinition)continue;
        const auto type=p.signatures[p.functions[s.detail].signature].result;
        using K=lowir::TypeKind;
        audit.functions.push_back({id,type.kind()==K::Void?Role::ByteAggregate:
            type.is_object()?Role::ByteRecord:type.kind()==K::Ptr?Role::ByteText:Role::ByteScalar});
    }
    return audit;
}

unsigned selection(lowir::Program& p,NativeStrictArithmeticAbi& audit) {
    Selector select(p);
    select.set_target(Target::Linux);
    select.set_eh_model(EhModel::Course);
    unsigned negatives=0,helpers=0,copies=0,calls=0,texts=0,packs=0,stack=0;
    for(auto& owner:audit.functions) {
        const U32 id=owner.symbol;
        Function mir;
        mir.record_abi_calls=true;
        select.select(id,mir);
        auto verify=[&]{return ValidateNativeStrictAbi(p,id,mir,nullptr,nullptr,nullptr,&audit);};
        auto change=[&](auto& field,auto bad) {
            auto old=field;
            field=bad;
            auto result=verify();
            field=old;
            require(!result.supported(),"accepted altered ABI or uninitialized home");
            ++negatives;
        };
        require(verify().supported(),"rejected unmodified ABI");
        change(audit.byte_domain,false);
        change(owner.role,Role::Value);
        change(owner.divisions,1u);
        for(auto& c:mir.abi_calls) {
            change(c.lowir_instruction,lowir::kNoId);
            change(c.stack_bytes,c.stack_bytes+8);
            ++calls;
        }
        if(owner.role==Role::ByteAggregate) {
            change(mir.parts.back().stack,24);
            change(mir.insts[0].ops[1].disp,24);
            for(int j:{2,3,4,5,6,8}) {
                auto& op=mir.insts[j];
                change(op.ops[0].disp,op.ops[0].disp+1);
                change(op.ops[1].reg,RAX);
                change(op.type,lowir::TypeKind::I64);
            }
            ++helpers;
        }
        U32* first_text=nullptr;
        for(auto& inst:mir.insts) {
            if(inst.op==Op::CopyBytes) {
                change(inst.aux,8u);
                change(inst.ops[1].disp,inst.ops[0].disp);
                ++copies;
            }
            if(inst.op==Op::Store&&inst.ops[0].reg==RSP) {
                change(inst.ops[0].disp,8);
                change(inst.ops[1].reg,RCX);
                ++stack;
            }
            if(inst.op==Op::Load&&inst.type==lowir::TypeKind::U16) {
                change(inst.ops[1].disp,inst.ops[1].disp+1);
                change(inst.type,lowir::TypeKind::U32);
                ++packs;
            }
            if(inst.op==Op::Mov&&inst.ops[1].kind==OperandKind::Symbol) {
                auto& target=inst.ops[1].symbol;
                if(!first_text)first_text=&target;
                else if(*first_text!=target) {
                    std::swap(*first_text,target);
                    require(!verify().supported(),"accepted exchanged literal addresses");
                    ++negatives;
                    std::swap(*first_text,target);
                }
                change(inst.ops[1].symbol,id);
                change(inst.ops[1].disp,1);
                ++texts;
            }
        }
        require(verify().supported(),"not restored after ABI controls");
    }
    require(helpers==1&&copies==3&&calls==13&&texts==33&&packs==1&&stack==5,
            "missing selector or text controls");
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
    require(ranges.size()==11&&stats.abi_functions==11&&stats.abi_calls==13&&
            stats.abi_stack_arguments==6&&stats.abi_register_arguments+6==stats.abi_parameter_checks&&
            proof.functions==11&&proof.arithmetic_functions==11&&proof.transfer_plan_checks==11&&
            proof.direct_transfer_checks==13&&proof.aggregate_calls==5&&proof.output_copies==3&&
            proof.jump_tables==4&&proof.table_entries==88,"incomplete physical coverage");
    std::vector<uint8_t> encoded,ordinary;
    encode_elf_object(object,encoded);
    if(!read_object_bytes(elf,ordinary,error))throw std::runtime_error(error);
    require(!encoded.empty()&&encoded==ordinary,"machine observation changed real source ELF");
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
        symbol.binding=binding==Binding::Weak?Binding::Global:Binding::Weak;refuse();symbol.binding=binding;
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
            const auto kind=r.type;
            r.type=kind==R_X86_64_PLT32?R_X86_64_PC32:R_X86_64_PLT32;refuse();r.type=kind;
            ++r.addend;refuse();--r.addend;
            ++relocations;
        }
    require(object.groups.size()==3,"missing real weak text groups");
    for(auto& g:object.groups) {
        const auto saved=g.signature;g.signature=0;refuse();g.signature=saved;
    }
    require(bytes==proof.code_bytes+4*proof.table_entries+proof.table_padding_bytes&&
            relocations==46&&verify().supported(),"missing physical controls or recovery");
    std::printf("S40STRICT_BYTE_MACHINE functions=%zu calls=%zu parameters=%llu abiReturns=%llu "
        "instructions=%zu branches=%zu transfers=%zu bytes=%zu entries=%zu padding=%zu "
        "MIR-refused=%u physical-refused=%u ELF=%zu\n",
        proof.functions,proof.direct_transfer_checks,static_cast<unsigned long long>(stats.abi_parameter_checks),
        static_cast<unsigned long long>(stats.abi_return_checks),proof.instructions,proof.branch_checks,
        proof.transfer_plan_checks,proof.code_bytes,proof.table_entries,proof.table_padding_bytes,
        selected,negatives+1,encoded.size());
}
}
int main(int argc,char** argv) {
    if(argc!=3)return 2;
    test(argv[1],argv[2]);
}

// SPDX-License-Identifier: Apache-2.0
// Synthetic join-only numeric/physical evidence mutations. Actual source,
// selection, independent byte decoding and ELF have their own real gates.
#include "native/object/native_program_target_abi.hpp"
#include <cassert>
#include <iostream>
using namespace native;
using namespace native::object;
using namespace cxc::gpu_compile;
using lowir::Type;using lowir::TypeKind;
namespace {
struct Fixture {
    lowir::Program program;
    ObjectFile object;
    NativeProgramCallerAbiSeal seal;
    NativeProgramSelectedAbiObservation selected;
    NativeProgramPhysicalAbiObservation physical;
    std::vector<MachineFunctionRange> ranges;
    uint32_t text=0,tag_text=0,rodata=0;
    Fixture() {
        program.target=target_model::Target::Linux;
        text=object.add_section(".text",SectionKind::Text,16);
        tag_text=object.add_section(".text.tag",SectionKind::Text,16);
        rodata=object.add_section(".rodata",SectionKind::Rodata,16);
        for(auto [section,bytes]:std::array<std::pair<uint32_t,unsigned>,3>{{{text,308},{tag_text,10},{rodata,48}}}) {
            object.sections[section].bytes.resize(bytes);object.sections[section].size=bytes;
        }
        seal.error=nullptr;seal.formal_attempted=true;seal.caller=4;seal.count=8;seal.control.error=nullptr;
        seal.provider_machine.error=nullptr;seal.layout.error=nullptr;
        selected.error=nullptr;selected.caller=4;selected.calls=8;selected.provider_calls=4;
        selected.tag_calls=4;selected.register_arguments=12;
        physical.error.clear();physical.control.error=nullptr;physical.provider_machine.error=nullptr;
        physical.provider_machine.echoes=3;physical.provider_machine.bytes=83;
        physical.generic_functions=5;physical.generic_bytes=305;physical.frame_bytes=96;
        physical.calls=8;physical.call_relocations=8;physical.caller_bytes=212;physical.tag_bytes=10;
        auto& elf=physical.layout_elf;auto& entry=physical.entry_abi;
        elf.error.clear();elf.exact_image_retained=true;elf.image_reused=true;elf.decoded_functions=5;elf.placed_bytes=48;
        entry.error=nullptr;entry.attempts=5;entry.definitions=5;entry.placed_decoded=5;
        entry.hidden_result_echo_observed=3;
        const auto layout_id=program.symbol_for(program.names.intern("layout",6));assert(layout_id==0);
        lowir::Global global{};program.declare_global(layout_id,lowir::SymbolKind::GlobalDefinition,global);
        auto& ls=program.symbols[layout_id];ls.metadata.linkage=ir_model::LLM_C;
        ls.metadata.binding=ir_model::SBM_STRONG;ls.metadata.storage=ir_model::GSM_READONLY;
        seal.layout.symbol=layout_id;
        Symbol data;data.name=object.add_string("layout");data.type=SymbolType::Object;
        data.binding=Binding::Global;data.section=rodata;data.size=48;
        elf.placed_object_symbol=object.add_symbol(data);elf.decoded_object_symbol=20;
        const unsigned offs[]={0,32,64,96,0},sizes[]={29,29,25,212,10};
        for(unsigned id=1;id<=5;++id) {
            const bool provider=id<=3,caller=id==4,tag=id==5;
            const auto name=std::string("function")+std::to_string(id);
            auto symbol=program.symbol_for(program.names.intern(name.data(),name.size()));assert(symbol==id);
            lowir::Signature sig{};sig.first_parameter=program.parameters.size();
            sig.result=Type::scalar(provider?TypeKind::Void:caller?TypeKind::I32:TypeKind::U8);
            sig.parameter_count=provider?2:tag?1:0;
            if(!caller) {
                lowir::Parameter p{};p.type=Type::pointer(8);p.object_bytes=24;
                if(provider){p.pass=ir_model::PPM_INDIRECT_RESULT;p.alias=ir_model::PALM_EXCLUSIVE_RESULT;}
                program.parameters.push_back(p);
                if(provider){lowir::Parameter value{};value.type=Type::scalar(TypeKind::I64);program.parameters.push_back(value);}
            }
            auto signature=program.add_signature(sig);
            program.declare_function(symbol,lowir::SymbolKind::FunctionDefinition,signature);
            auto& src=program.symbols[symbol];src.metadata.binding=tag?ir_model::SBM_WEAK:ir_model::SBM_STRONG;
            Symbol sym;sym.name=object.add_string(name);sym.type=SymbolType::Function;
            sym.binding=tag?Binding::Weak:Binding::Global;sym.section=tag?tag_text:text;
            sym.value=offs[id-1];sym.size=sizes[id-1];auto placed=object.add_symbol(sym);
            ranges.push_back({symbol,placed,sym.section,sym.value,sym.size});
            auto& row=entry.rows[id-1];row.error=nullptr;row.role=provider?NativeProgramEntryRole::provider:
                caller?NativeProgramEntryRole::caller:NativeProgramEntryRole::tag;
            row.symbol=symbol;row.signature=signature;row.linkage=src.metadata.linkage;
            row.binding=src.metadata.binding;row.visibility=src.metadata.visibility;
            row.unwind=sig.boundary.unwind;row.parameters=sig.parameter_count;
            for(unsigned k=0;k<row.parameters;++k) {
                const auto& p=program.parameters[sig.first_parameter+k];
                row.params[k]={unsigned(p.type.kind()),8,unsigned(k?RSI:RDI),unsigned(p.pass),
                    unsigned(p.alias),p.object_bytes,0};
            }
            row.return_type=unsigned(sig.result.kind());row.return_parts=provider?0:1;
            row.return_register=provider?kNoReg:RAX;row.hidden_result_echo=provider;
            row.frame_bytes=provider?16:caller?96:0;row.returns=caller?5:1;row.direct_calls=caller?8:0;
            row.placed_symbol=placed;row.decoded_symbol=id+10;row.section=sym.section;
            row.offset=sym.value;row.size=sym.size;elf.decoded_rows[id-1]={symbol,placed,row.decoded_symbol};
            if(provider)seal.provider_machine.rows[id-1].symbol=symbol;
        }
        const unsigned callees[]={3,5,3,5,1,5,2,5},offsets[]={22,31,72,81,118,127,167,176};
        for(unsigned i=0;i<8;++i) {
            auto& s=seal.sites[i];s.call=i+1;s.callee=callees[i];s.slot=i/2;s.provider=i%2==0;
            auto& target=entry.rows[s.callee-1];s.signature=target.signature;
            auto& x=selected.rows[i];x.site=s;x.mir_instruction=i+10;
            x.argument_mask=reg_bit(RDI)|(s.provider?reg_bit(RSI):0);
            x.return_type=target.return_type;x.return_register=target.return_register;x.return_parts=target.return_parts;
            object.sections[text].bytes[96+offsets[i]]=0xe8;
            object.sections[text].relocations.push_back({96+offsets[i]+1,R_X86_64_PLT32,target.placed_symbol,-4});
            auto& a=physical.slots[i/2];a.slot=i/2;
            if(s.provider)a.provider_call_offset=offsets[i];else a.tag_call_offset=offsets[i];
        }
    }
    NativeProgramTargetAbiObservation run(){return observe_native_program_target_abi(program,object,ranges,seal,selected,physical);}
};
template<class M>void reject(M m){Fixture f;m(f);auto r=f.run();assert(!r.observed()&&r.error&&r.definitions==0&&r.calls==0);}
}
int main(){
    Fixture f;auto r=f.run();
    assert(r.observed()&&r.caller==4&&r.definitions==5&&r.parameters==7&&r.returns==9&&r.calls==8&&
        r.register_arguments==12&&r.aligned_calls==8&&r.preserved_frames==5&&r.echoes==3&&
        r.symbol_identities==5&&r.decoded_identities==5);
    for(const auto& x:r.rows)assert(x.stack_aligned&&!x.stack_bytes&&x.physical_return_register==RAX);
    std::swap(f.ranges[0],f.ranges[4]);std::swap(f.physical.entry_abi.rows[0],f.physical.entry_abi.rows[4]);assert(f.run().observed());
    reject([](auto& f){f.seal.formal_attempted=false;});
    reject([](auto& f){f.physical.entry_abi.error="actual entry failure";});
    reject([](auto& f){f.physical.control.error="actual control failure";});
    reject([](auto& f){f.physical.provider_machine.error="actual machine failure";});
    {Fixture retained;retained.physical.layout_elf.image_reused=false;assert(retained.run().observed());}
    reject([](auto& f){f.physical.layout_elf.exact_image_retained=false;});
    reject([](auto& f){f.program.symbols[1].metadata.visibility=ir_model::SV_HIDDEN;});
    reject([](auto& f){f.object.symbols[f.ranges[0].object_symbol].visibility=Visibility::Hidden;});
    reject([](auto& f){f.object.symbols[f.ranges[0].object_symbol].binding=Binding::Weak;});
    reject([](auto& f){f.program.functions[f.program.symbols[1].detail].signature=1;});
    reject([](auto& f){f.program.parameters[0].alias=ir_model::PALM_DEFAULT;});
    reject([](auto& f){f.physical.entry_abi.rows[0].hidden_result_echo=false;});
    reject([](auto& f){f.physical.provider_machine.echoes=2;});
    reject([](auto& f){f.physical.entry_abi.rows[3].frame_bytes=88;});
    reject([](auto& f){f.physical.entry_abi.rows[3].preserve_mask=reg_bit(RBX);});
    reject([](auto& f){f.physical.layout_elf.decoded_rows[0].decoded=99;});
    reject([](auto& f){f.physical.entry_abi.rows[1].decoded_symbol=f.physical.entry_abi.rows[0].decoded_symbol;});
    reject([](auto& f){f.physical.layout_elf.placed_object_symbol=f.ranges[0].object_symbol;});
    reject([](auto& f){f.selected.rows[0].site.signature=0;});
    reject([](auto& f){f.selected.rows[0].argument_mask=reg_bit(RDI);});
    reject([](auto& f){f.selected.rows[0].stack_bytes=8;});
    reject([](auto& f){f.selected.rows[1].mir_instruction=f.selected.rows[0].mir_instruction;});
    reject([](auto& f){f.physical.slots[0].provider_call_offset=23;});
    reject([](auto& f){f.object.sections[f.text].relocations[0].symbol=f.ranges[0].object_symbol;});
    reject([](auto& f){f.object.sections[f.tag_text].relocations.push_back({1,R_X86_64_PLT32,1,-4});});
    reject([](auto& f){f.program.declare_function(f.program.symbol_for(f.program.names.intern("extra",5)),
        lowir::SymbolKind::FunctionDefinition,0);});
    std::cout<<"same Program target ABI join 3 shapes (including private retained) + 25 refusals\n";
}

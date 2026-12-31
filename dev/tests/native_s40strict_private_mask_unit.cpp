// SPDX-License-Identifier: Apache-2.0
// Pass the six-function binary128 mask fixture's actual LowIR and ELF,
// followed by the existing inline-constant errno fixture's actual ELF.
// This is an initializer and physical object test, not source admission.
#include "driver/native_strict_constant_object.h"
#include "lowir/text_reader.h"
#include "lowir/validator.h"
#include "native/object/elf_object.h"
#include <cstdio>
#include <stdexcept>

namespace {
void require(bool ok,const char* what) {
    if(!ok)throw std::runtime_error(what);
}
unsigned rejected=0;
template<class T,class V,class Test>
void refuse(T& object,V value,Test accepts) {
    const auto saved=object;
    object=value;
    const bool accepted=accepts();
    object=saved;
    require(!accepted,"admitted changed physical evidence");
    ++rejected;
}
}

int main(int argc,char** argv) {
    using namespace native::object;
    require(argc==4,"expected mask.lowir mask.obj inline.obj");
    std::string error;
    lowir::Program p;
    require(lowir::read_program_files(p,{argv[1]},error),"mask LowIR read");
    lowir::Diagnostic invalid;
    require(lowir::validate_constructed_program(p,invalid),"invalid constructed LowIR");
    driver::NativeStrictReport report;
    const uint64_t expected[]={uint64_t(1)<<63,uint64_t(0x7fff)<<48,(uint64_t(1)<<48)-1};
    unsigned count=0;
    uint32_t first=lowir::kNoId;
    for(uint32_t i=0;i<p.symbols.size();++i) {
        if(p.symbols[i].kind!=lowir::SymbolKind::GlobalDefinition)continue;
        if(!count)first=i;
        require(count<3&&driver::strict_private_mask_initializer(p,i,expected[count],report),"mask initializer");
        ++count;
    }
    require(count==3&&report.private_masks.size()==3&&report.inline_constants.empty(),"mask identities");
    auto& sym=p.symbols[first];
    auto& g=p.globals[sym.detail];
    const auto initializer=[&] {
        driver::NativeStrictReport other;
        return driver::strict_private_mask_initializer(p,first,expected[0],other);
    };
    refuse(g.typed,false,initializer);
    refuse(g.type,lowir::Type::scalar(lowir::TypeKind::U32),initializer);
    refuse(g.init,lowir::GlobalInit::Zero,initializer);
    refuse(g.constant.bits.low,0,initializer);
    refuse(g.constant.bits.high,1,initializer);
    refuse(sym.metadata.binding,ir_model::SBM_WEAK,initializer);
    refuse(sym.metadata.storage,ir_model::GSM_THREAD_LOCAL,initializer);
    refuse(sym.metadata.object,0,initializer);
    refuse(sym.metadata.tls_for,first,initializer);
    require(initializer(),"restored mask initializer");
    ObjectFile mask;
    require(read_elf_object(argv[2],mask,error),"mask ELF read");
    const auto valid=[&] {return driver::strict_constant_objects(mask,report);};
    require(valid(),"mask physical witness");
    unsigned a=0,b=0;
    for(uint32_t i=1;i<mask.symbols.size();++i) {
        if(mask.symbols[i].type!=SymbolType::Object)continue;
        if(mask.symbols[i].value==0)a=i;
        if(mask.symbols[i].value==8)b=i;
    }
    require(a&&b,"mask slots");
    auto& x=mask.symbols[a];
    auto& y=mask.symbols[b];
    auto& pool=mask.sections[x.section];
    refuse(x.binding,Binding::Weak,valid);
    refuse(x.visibility,Visibility::Hidden,valid);
    refuse(x.type,SymbolType::Function,valid);
    refuse(x.name,y.name,valid);
    refuse(x.name,UINT32_MAX,valid);
    refuse(x.section,mask.sections.size(),valid);
    refuse(y.value,0,valid);
    refuse(y.value,1,valid);
    refuse(y.value,pool.size,valid);
    refuse(pool.group,0,valid);
    refuse(pool.align,4,valid);
    refuse(pool.kind,SectionKind::Data,valid);
    refuse(pool.name,UINT32_MAX,valid);
    refuse(pool.bytes[7],0,valid);
    refuse(report.private_masks[0].bits,0,valid);
    refuse(report.private_masks[1].name,report.private_masks[0].name,valid);
    mask.sections[1].relocations.push_back({0,R_X86_64_64,a,0});
    require(!valid(),"incoming relocation to mask");++rejected;
    mask.sections[1].relocations.pop_back();
    mask.groups.push_back({a,{x.section}});
    require(!valid(),"grouped private mask");++rejected;
    mask.groups.pop_back();
    require(valid(),"restored mask object");

    ObjectFile weak;
    require(read_elf_object(argv[3],weak,error),"inline ELF read");
    driver::NativeStrictReport in;
    in.inline_constants={{"CX_EOWNERDEAD",130},{"CX_ENOTRECOVERABLE",131}};
    const auto inline_ok=[&] {return driver::strict_constant_objects(weak,in);};
    require(inline_ok()&&weak.groups.size()==2,"inline physical witness");
    auto& one=weak.symbols[weak.groups[0].signature];
    auto& two=weak.symbols[weak.groups[1].signature];
    refuse(one.name,two.name,inline_ok);
    refuse(one.binding,Binding::Global,inline_ok);
    refuse(one.section,weak.sections.size(),inline_ok);
    refuse(weak.groups[1].signature,weak.groups[0].signature,inline_ok);
    refuse(weak.groups[1].sections[0],one.section,inline_ok);
    weak.groups.push_back(weak.groups[0]);
    require(!inline_ok(),"competing COMDAT owner");++rejected;
    weak.groups.pop_back();
    require(inline_ok(),"restored inline object");
    std::printf("S40STRICT_PRIVATE_MASK masks=%u inline=2 rejected=%u\n",count,rejected);
}

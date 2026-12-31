// SPDX-License-Identifier: Apache-2.0
// Read the LowIR and Strict ELF for local-alias.cpp from span_inputs_cli.
#include "driver/native_strict_constant_object.h"
#include "lowir/text_reader.h"
#include "lowir/validator.h"
#include "native/object/elf_object.h"
#include <cstdio>
#include <stdexcept>

namespace {
void require(bool ok) {
    if(!ok)throw std::runtime_error("extent witness did not match the fixture");
}
unsigned refusals=0;
template<class T,class U,class Accept>
void reject(T& item,U replacement,Accept accepts) {
    const auto original=item;
    item=replacement;
    require(!accepts());
    item=original;
    ++refusals;
}
}

int main(int argc,char** argv) {
    using namespace native::object;
    require(argc==3);
    std::string error;
    lowir::Program p;
    require(lowir::read_program_files(p,{argv[1]},error));
    lowir::Diagnostic invalid;
    require(lowir::validate_constructed_program(p,invalid));
    uint32_t id=lowir::kNoId;
    for(uint32_t i=0;i<p.symbols.size();++i) {
        if(p.symbols[i].kind!=lowir::SymbolKind::GlobalDefinition)continue;
        require(id==lowir::kNoId);
        id=i;
    }
    auto verify=[&](driver::NativeStrictReport& r) {
        return driver::strict_word_initializer(p,id,UINT64_MAX,r,driver::StrictWord::InlineExtent);
    };
    driver::NativeStrictReport proof;
    require(id!=lowir::kNoId&&verify(proof)&&proof.inline_extents.size()==1&&proof.private_masks.empty());
    const auto initializer=[&] {driver::NativeStrictReport r;return verify(r);};
    const auto private_word=[&] {
        driver::NativeStrictReport r;
        return driver::strict_private_mask_initializer(p,id,UINT64_MAX,r);
    };
    require(!private_word());
    auto& s=p.symbols[id];
    auto& global=p.globals[s.detail];
    reject(global.typed,false,initializer);
    reject(global.type,lowir::Type::scalar(lowir::TypeKind::U32),initializer);
    reject(global.init,lowir::GlobalInit::Zero,initializer);
    reject(global.constant.bits.high,0,initializer);
    reject(global.constant.bits.low,UINT64_MAX-1,initializer);
    reject(s.metadata.binding,ir_model::SBM_INTERNAL,initializer);
    reject(s.metadata.storage,ir_model::GSM_THREAD_LOCAL,initializer);
    reject(s.metadata.object,0,initializer);
    reject(s.metadata.tls_for,id,initializer);
    require(initializer());
    ObjectFile object;
    require(read_elf_object(argv[2],object,error));
    const auto valid=[&] {return driver::strict_constant_objects(object,proof);};
    require(valid());
    uint32_t index=0;
    for(uint32_t i=1;i<object.symbols.size();++i) {
        if(object.symbols[i].type!=SymbolType::Object)continue;
        require(!index);
        index=i;
    }
    require(index);
    auto& entry=object.symbols[index];
    auto& data=object.sections[entry.section];
    auto& group=object.groups[data.group];
    reject(entry.binding,Binding::Local,valid);
    reject(entry.visibility,Visibility::Hidden,valid);
    reject(entry.size,4,valid);
    reject(entry.value,1,valid);
    reject(data.align,4,valid);
    reject(data.bytes[0],0,valid);
    reject(data.bytes[7],0,valid);
    reject(group.signature,0,valid);
    reject(group.sections[0],0,valid);
    reject(data.group,kNoGroup,valid);
    reject(proof.inline_extents[0].bits,UINT64_MAX-1,valid);
    require(valid());
    std::printf("Checked LP64 extent against LowIR and ELF with %u rejected changes\n",refusals);
}

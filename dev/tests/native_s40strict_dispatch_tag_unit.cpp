// SPDX-License-Identifier: Apache-2.0
// Consume the actual tag.lowir and tag.o from native_s40strict_dispatch_tag_cli.py.
// Mutations exercise the two physical witnesses without source admission.
#include "driver/native_strict_constant_object.h"
#include "lowir/text_reader.h"
#include "lowir/validator.h"
#include "native/object/elf_object.h"
#include <cstdio>
#include <stdexcept>

namespace {
void require(bool valid,const char* detail) {
    if(!valid)throw std::runtime_error(detail);
}
unsigned rejected=0;
template<class T,class V,class Check>
void reject(T& slot,V bad,Check check) {
    const T good=slot;
    slot=bad;
    const bool ok=check();
    slot=good;
    require(!ok,"admitted modified dispatch tag");
    ++rejected;
}
}

int main(int argc,char** argv) {
    require(argc==3,"expected tag.lowir tag.o");
    lowir::Program program;
    lowir::Diagnostic invalid;
    std::string error;
    require(lowir::read_program_files(program,{argv[1]},error)&&
            lowir::validate_constructed_program(program,invalid),"invalid LowIR input");
    uint32_t id=lowir::kNoId;
    for(uint32_t i=0;i<program.symbols.size();++i) {
        if(program.symbols[i].kind!=lowir::SymbolKind::GlobalDefinition)continue;
        require(id==lowir::kNoId,"extra definition");
        id=i;
    }
    driver::NativeStrictReport report;
    require(driver::strict_tag_initializer(program,id,report)&&report.inline_tags.size()==1&&
            report.inline_tags[0].name=="_ZN3app5tokenE"&&!report.inline_tags[0].bits,"wrong tag initializer");
    auto& symbol=program.symbols[id];
    auto& g=program.globals[symbol.detail];
    auto& item=program.data_items[g.first_item];
    const auto valid=[&] {
        driver::NativeStrictReport copy;
        return driver::strict_tag_initializer(program,id,copy);
    };
    reject(symbol.kind,lowir::SymbolKind::GlobalDeclaration,valid);
    reject(symbol.metadata.object,0,valid);
    reject(symbol.metadata.binding,ir_model::SBM_INTERNAL,valid);
    reject(symbol.metadata.storage,ir_model::GSM_THREAD_LOCAL,valid);
    reject(symbol.metadata.tls_for,id,valid);
    reject(g.typed,true,valid);
    reject(g.type,lowir::Type::scalar(lowir::TypeKind::I8),valid);
    reject(g.init,lowir::GlobalInit::Zero,valid);
    reject(g.item_count,0,valid);
    reject(g.item_count,2,valid);
    reject(g.first_item,lowir::kNoId,valid);
    reject(item.kind,lowir::DataItemKind::Address,valid);
    reject(item.amount,0,valid);
    reject(item.amount,2,valid);
    require(valid(),"restored initializer");
    native::object::ObjectFile elf;
    require(native::object::read_elf_object(argv[2],elf,error),"invalid ELF input");
    const auto checked=[&] {return driver::strict_constant_objects(elf,report);};
    require(checked()&&elf.groups.size()==1,"missing physical tag");
    auto& group=elf.groups.front();
    auto& obj=elf.symbols.at(group.signature);
    auto& sec=elf.sections.at(obj.section);
    reject(report.inline_tags[0].bits,1,checked);
    reject(group.signature,0,checked);
    reject(sec.align,1,checked);
    reject(sec.bytes.at(0),1,checked);
    reject(obj.size,4,checked);
    reject(obj.value,1,checked);
    reject(obj.binding,native::object::Binding::Local,checked);
    require(checked(),"restored ELF");
    std::printf("Dispatch tag initializer and ELF verified with %u refusals\n",rejected);
}

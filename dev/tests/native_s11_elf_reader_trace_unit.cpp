// SPDX-License-Identifier: Apache-2.0
// Actual ELF reader boundary test, fed only a real source-built native object.
#include "native/object/elf_object.h"
#include "native/object/elf_format.h"
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>
#include <utility>

namespace {
using namespace native::object;
using Image = std::vector<uint8_t>;

void require(bool condition, const char* why) {
    if (!condition) {
        std::cerr << "ELF reader trace assertion: " << why << '\n';
        std::exit(1);
    }
}

uint64_t get(const Image& data, size_t off, unsigned width) {
    require(off<=data.size() && width<=data.size()-off,"test ELF field range");
    return get_le(data.data()+off,width);
}
void set(Image& data,size_t off,unsigned width,uint64_t value) {
    require(off<=data.size() && width<=data.size()-off,"test ELF mutation range");
    for (unsigned i=0;i<width;++i) data[off+i]=static_cast<uint8_t>(value>>(8*i));
}
void reject(Image image,const char* label,const char* diagnostic) {
    ObjectFile result; result.path=label;
    std::string error;
    require(!decode_elf_object(image,result,error),"malformed image must be rejected");
    require(error.find(diagnostic)!=std::string::npos,"specific reader diagnostic");
    std::cout << "rejected " << label << ": " << error << '\n';
}
}

int main(int argc,char** argv) {
    using namespace native::object;
    require(argc==2,"actual native .o path required");
    Image image; std::string error;
    require(read_object_bytes(argv[1],image,error),"read actual object");
    ObjectFile result; result.path=argv[1];
    require(decode_elf_object(image,result,error),"actual reader accepts genuine object");
    require(result.architecture==target_model::Architecture::X86_64,"x86-64 machine");
    size_t text_bytes=0,relocations=0,functions=0,probe_count=0,bias_count=0,sink_count=0;
    for (const auto& section:result.sections) {
        if (section.kind==SectionKind::Text) text_bytes+=section.bytes.size();
        relocations+=section.relocations.size();
        for (const auto& reloc:section.relocations) {
            require(reloc.symbol<result.symbols.size(),"decoded relocation symbol range");
            require(reloc.offset<section.size,"decoded relocation offset range");
        }
    }
    for (size_t i=1;i<result.symbols.size();++i) {
        const auto& sym=result.symbols[i];
        const std::string name=result.symbol_name(i);
        if (name=="bias") {
            require(sym.type==SymbolType::Object && sym.section<result.sections.size() &&
                    result.sections[sym.section].kind==SectionKind::Data,"real initialized global storage");
            ++bias_count;
        }
        if (name=="sink") {
            require(sym.type==SymbolType::Object && sym.section<result.sections.size() &&
                    result.sections[sym.section].kind==SectionKind::Bss,"real zero-fill global storage");
            ++sink_count;
        }
        if (sym.type!=SymbolType::Function || sym.section==kUndefinedSection) continue;
        require(sym.section<result.sections.size(),"decoded function section");
        const auto& section=result.sections[sym.section];
        require(section.kind==SectionKind::Text && sym.size>0 &&
                sym.value<=section.size && sym.size<=section.size-sym.value,"decoded function byte range");
        ++functions;
        if (name.starts_with("probe")) ++probe_count;
    }
    require(functions>=132 && probe_count==128 && bias_count==1 && sink_count==1 && text_bytes>0 && relocations>0,
            "actual model sizes and source identities");
    std::cout << "reader decoded sections="<<result.sections.size()
              <<" symbols="<<result.symbols.size()<<" functions="<<functions
              <<" probes="<<probe_count<<" text_bytes="<<text_bytes<<" loaded_relocations="<<relocations<<'\n';

    // The controlled negatives are bounded structural corruptions of private
    // in-memory copies. They are never written or executed. Use only a valid
    // real fixture and the same production decoder for every negative.
    reject(Image(image.begin(),image.begin()+16),"truncated-header","not an ELF object");
    const auto table=get(image,40,8);
    const auto count=get(image,60,2);
    require(count>0 && count<kShnLoreserve && get(image,58,2)==kSectionHeaderBytes,"normal fixture section numbering");
    auto sh=[&](size_t index){require(index<count,"test section index");return table+index*kSectionHeaderBytes;};
    Image broken=image;
    set(broken,40,8,image.size()+1);
    reject(std::move(broken),"invalid-section-table","malformed section header table");

    size_t sym_header=0,rela_header=0,target_header=0;
    for (size_t i=1;i<count;++i) {
        const size_t h=sh(i);
        const auto type=get(image,h+4,4);
        if (type==kShtSymtab) sym_header=h;
        if (type==kShtRela && get(image,h+32,8)>=kRelaBytes) {
            const auto target=get(image,h+44,4);
            const auto t=sh(target);
            if ((get(image,t+8,8)&(kShfAlloc|kShfExecinstr))==(kShfAlloc|kShfExecinstr)) {
                rela_header=h;target_header=t;
            }
        }
    }
    require(sym_header && rela_header && target_header,"actual symtab and text relocations");
    broken=image;
    set(broken,target_header+32,8,image.size()+1);
    reject(std::move(broken),"section-size-out-of-range","section extends past the end of the file");

    const auto symoff=get(image,sym_header+24,8);
    broken=image;
    set(broken,symoff+kSymbolBytes+6,2,count);
    reject(std::move(broken),"symbol-section-out-of-range","symbol section index out of range");
    broken=image;
    set(broken,sym_header+40,4,count);
    reject(std::move(broken),"symbol-table-link","malformed symbol table");

    const auto relaoff=get(image,rela_header+24,8);
    broken=image;
    const auto old_info=get(image,relaoff+8,8);
    const auto num_symbols=get(image,sym_header+32,8)/kSymbolBytes;
    set(broken,relaoff+8,8,(num_symbols<<32)|(old_info&0xffffffffu));
    reject(std::move(broken),"relocation-symbol-out-of-range","relocation out of range");
    broken=image;
    set(broken,relaoff,8,get(image,target_header+32,8)+1);
    reject(std::move(broken),"relocation-offset-out-of-range","relocation out of range");

    std::cout << "S11_ELF_READER_TRACE_UNIT_PASS genuine_functions="<<functions<<" negative_buffers=7\n";
}


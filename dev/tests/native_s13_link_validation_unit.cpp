// SPDX-License-Identifier: Apache-2.0
#include "../src/native/link/link_input_validation.h"
#include "../src/native/object/elf_format.h"
#include "../src/native/object/elf_object.h"

#include <iostream>
#include <stdexcept>
#include <utility>
#include <tuple>

namespace {
using namespace native;
using namespace native::object;
using namespace native::link;

unsigned passed = 0;
void require(bool condition, const char* name)
{
    if (!condition) throw std::runtime_error(name);
    ++passed;
    std::cout << name << " PASS\n";
}
ObjectFile valid_object()
{
    ObjectFile f;
    f.path = "unit-model";
    const auto text = f.add_section(".text", SectionKind::Text, 16);
    f.sections[text].bytes.assign(8, 0);
    f.sections[text].size = 8;
    Symbol symbol;
    symbol.name = f.add_string("work");
    symbol.binding = Binding::Global;
    symbol.type = SymbolType::Function;
    symbol.section = text;
    symbol.size = 8;
    const auto def = f.add_symbol(symbol);
    f.sections[text].relocations.push_back({0, R_X86_64_PC32, def, 0});
    return f;
}
template<class Edit>
void bad_model(const char* name, const char* reason, Edit edit)
{
    auto file = valid_object();
    edit(file);
    LinkInputValidationStats stats;
    std::string error;
    require(!validate_x86_link_input(file, stats, error) && !stats.objects &&
        error.find(reason) != std::string::npos, name);
}
void numeric(const char* name, uint32_t type, uint64_t symbol, int64_t addend,
    uint64_t place, uint64_t got, bool ok, unsigned expected_width, uint64_t expected_value = 0)
{
    unsigned width = 99;
    uint64_t value = 99;
    bool accepted = compute_x86_relocation(type, symbol, addend, place, got, width, value);
    require(accepted == ok && width == expected_width &&
        (!ok || value == expected_value), name);
}
void program_header(std::vector<uint8_t>& out, uint32_t type, uint32_t flags,
    uint64_t offset, uint64_t address, uint64_t file, uint64_t memory, uint64_t align)
{
    put32(out,type); put32(out,flags); put64(out,offset); put64(out,address); put64(out,address);
    put64(out,file); put64(out,memory); put64(out,align);
}
struct HeaderFixture
{
    ExecutableLayout layout;
    std::vector<uint8_t> header;
    uint64_t file_bytes = 8196;
    explicit HeaderFixture(bool tls=false)
    {
        layout.target = Target::Linux;
        layout.headers = tls?5:4; layout.has_rodata = true; layout.has_data = true;
        layout.text_offset = tls?352:288; layout.text_address = 0x400000+layout.text_offset;
        layout.rodata_offset = 4096; layout.rodata_address = 0x401000;
        layout.data_offset = 8192; layout.data_address = 0x402000;
        layout.bss_address = 0x402040;
        put_elf_ident(header); put16(header,kEtExec);put16(header,kEmX86_64);
        put32(header,1);put64(header,layout.text_address);put64(header,kElfHeaderBytes);
        put64(header,0);put32(header,0);put16(header,kElfHeaderBytes);
        put16(header,kProgramHeaderBytes);put16(header,layout.headers);
        put16(header,0);put16(header,0);put16(header,0);
        program_header(header,1,5,0,0x400000,layout.text_offset+16,layout.text_offset+16,4096);
        program_header(header,1,4,4096,0x401000,8,8,4096);
        program_header(header,1,6,8192,0x402000,4,72,4096);
        if(tls) {
            layout.has_tls=true; layout.tls_offset=8192; layout.tls_address=0x402000;
            layout.tls_file_bytes=4;layout.tls_memory_bytes=32;layout.tls_align=16;
            program_header(header,7,4,layout.tls_offset,layout.tls_address,4,32,16);
        }
        program_header(header,0x6474e551,6,0,0,0,0,16);
    }
    bool valid(std::string& error) const
    {
        return validate_x86_link_image_header(header,file_bytes,layout,layout.text_address,16,8,8,8,error);
    }
};
template<class Edit>
void bad_header(const char* name, const char* reason, Edit edit)
{
    HeaderFixture fixture;
    edit(fixture);
    std::string error;
    require(!fixture.valid(error) && error.find(reason) != std::string::npos, name);
}
}

int main()
{
    try
    {
        auto file = valid_object();
        LinkInputValidationStats stats;
        std::string error;
        require(validate_x86_link_input(file, stats, error) && stats.objects == 1 &&
            stats.sections == 1 && stats.symbols == 1 && stats.relocations == 1 &&
            stats.relocation_bytes == 4, "object-model-counts");
        file.sections[1].relocations.push_back({8,R_X86_64_NONE,0,0});
        LinkInputValidationStats no_op;
        require(validate_x86_link_input(file,no_op,error) && no_op.relocations == 2 &&
            no_op.relocation_bytes == 4, "one-past-end-noop");
        bad_model("section-alignment","alignment",[](auto& f){ f.sections[1].align=3; });
        bad_model("section-extent","stored bytes",[](auto& f){ f.sections[1].size=9; });
        bad_model("name-offset","name",[](auto& f){ f.symbols[1].name=10000; });
        bad_model("unterminated-name-table","tables",[](auto& f){ f.strings.back()='x'; });
        bad_model("symbol-section","section index",[](auto& f){ f.symbols[1].section=17; });
        bad_model("symbol-extent","extent",[](auto& f){ f.symbols[1].size=9; });
        bad_model("common-alignment","common symbol",[](auto& f){ f.symbols[1].section=kCommonSection;f.symbols[1].value=3; });
        bad_model("relocation-width","outside its section",[](auto& f){ f.sections[1].relocations[0].offset=5; });
        bad_model("relocation-symbol","symbol outside",[](auto& f){ f.sections[1].relocations[0].symbol=7; });
        bad_model("unsupported-relocation","unsupported relocation",[](auto& f){ f.sections[1].relocations[0].type=R_I386_GOT; });
        bad_model("zero-filled-relocation","zero-filled",[](auto& f){ f.sections[1].kind=SectionKind::Bss; f.sections[1].bytes.clear(); });
        bad_model("group-signature","signature",[](auto& f){ f.groups.push_back(Group{7,{1}}); });
        bad_model("group-member","group member",[](auto& f){ f.groups.push_back(Group{1,{2}}); });
        bad_model("group-repeated-member","group member",[](auto& f){ f.groups.push_back(Group{1,{1,1}}); });
        bad_model("group-reverse-index","membership",[](auto& f){ f.sections[1].group=1; });
        {
            auto f=valid_object();f.groups.push_back(Group{1,{1}});f.sections[1].group=0;
            LinkInputValidationStats group_stats;
            require(validate_x86_link_input(f,group_stats,error) && group_stats.groups==1,"group-model-count");
        }
        // The actual object encoder/decoder: all malformed variants stay
        // exclusively in memory and are never linked or executed.
        std::vector<uint8_t> encoded;
        auto wire_model = valid_object();
        encode_elf_object(wire_model, encoded);
        {
            ObjectFile decoded;
            LinkInputValidationStats decoded_stats;
            require(decode_elf_object(encoded,decoded,error) &&
                validate_x86_link_input(decoded,decoded_stats,error) &&
                decoded_stats.relocations == 1,"actual-elf-model-read");
        }
        const auto section_table = get_le(encoded.data()+40,8);
        const auto section_count = get_le(encoded.data()+60,2);
        const auto section_names = get_le(encoded.data()+62,2);
        uint64_t symbol_table = 0, symbol_names = 0, relocs = 0;
        for (uint64_t row=1; row<section_count; ++row) {
            const auto at = section_table + row*kSectionHeaderBytes;
            const auto kind=get_le(encoded.data()+at+4,4);
            if(kind==kShtSymtab) {
                symbol_table=at;
                symbol_names=section_table+get_le(encoded.data()+at+40,4)*kSectionHeaderBytes;
            }
            if(kind==kShtRela) relocs=at;
        }
        const auto bad_decode = [&](const char* name,uint64_t at,const char* diagnostic) {
            auto bytes=encoded; bytes.at(at)=0xff;
            ObjectFile decoded;
            require(!decode_elf_object(bytes,decoded,error) &&
                error.find(diagnostic)!=std::string::npos,name);
        };
        const auto bad_terminator = [&](const char* name,uint64_t row,const char* diagnostic) {
            const auto offset=get_le(encoded.data()+row+24,8),size=get_le(encoded.data()+row+32,8);
            bad_decode(name,offset+size-1,diagnostic);
        };
        bad_terminator("wire-symbol-string-table",symbol_names,"malformed string table");
        bad_terminator("wire-section-string-table",section_table+section_names*kSectionHeaderBytes,"malformed section name table");
        // Reduce the declared table extent by one to keep all file ranges
        // valid but force the reader to reject a partial record.
        for(const auto& [row,name,diagnostic]:
            { std::tuple{symbol_table,"wire-partial-symbol","malformed symbol table"},
              std::tuple{relocs,"wire-partial-relocation","malformed relocation table"} }) {
            auto bytes=encoded;
            --bytes.at(row+32);
            ObjectFile decoded;
            require(!decode_elf_object(bytes,decoded,error) &&
                error.find(diagnostic)!=std::string::npos,name);
        }
        // Real TLS model and object-wire round trip. Only the linked
        // executable integration executes lawful compiler-produced code.
        {
            auto model=valid_object();
            const auto data=model.add_section(".tdata",SectionKind::TlsData,16);
            model.sections[data].bytes={42,0,0,0};
            model.sections[data].size=4;
            const auto bss=model.add_section(".tbss",SectionKind::TlsBss,8);
            model.sections[bss].size=16;
            Symbol tls; tls.name=model.add_string("tls_value");tls.binding=Binding::Global;
            tls.type=SymbolType::Tls;tls.section=data;tls.size=4;
            const auto defined=model.add_symbol(tls);
            tls.name=model.add_string("tls_zero");tls.section=bss;tls.size=8;
            model.add_symbol(tls);
            tls.name=model.add_string("tls_external");tls.section=kUndefinedSection;tls.size=0;
            const auto unresolved=model.add_symbol(tls);
            model.sections[1].relocations.push_back({4,R_X86_64_TPOFF32,defined,0});
            LinkInputValidationStats tls_stats;
            require(validate_x86_link_input(model,tls_stats,error) &&
                tls_stats.sections==3 && tls_stats.relocations==2,"tls-model");
            model.sections[1].relocations.back().type=R_X86_64_GOTTPOFF;
            model.sections[1].relocations.back().symbol=unresolved;
            LinkInputValidationStats extern_stats;
            require(validate_x86_link_input(model,extern_stats,error),"tls-undefined-model");
            std::vector<uint8_t> wire;
            encode_elf_object(model,wire);
            ObjectFile decoded;
            LinkInputValidationStats decoded_stats;
            require(decode_elf_object(wire,decoded,error) &&
                validate_x86_link_input(decoded,decoded_stats,error),"tls-elf-roundtrip");
            unsigned tls_definitions=0,tls_undefined=0,tls_data=0,tls_bss=0;
            for(const auto& entry:decoded.symbols) if(entry.type==SymbolType::Tls)
                entry.section==kUndefinedSection?++tls_undefined:++tls_definitions;
            for(const auto& section:decoded.sections) {
                if(section.kind==SectionKind::TlsData && section.size==4 && section.bytes.size()==4) ++tls_data;
                if(section.kind==SectionKind::TlsBss && section.size==16 && section.bytes.empty()) ++tls_bss;
            }
            require(tls_definitions==2 && tls_undefined==1 && tls_data==1 && tls_bss==1,
                "tls-actual-wire-storage-kinds");
        }
        bad_model("tls-relocation-nontls","storage kind",[](auto& f){
            f.sections[1].relocations[0].type=R_X86_64_TPOFF32;
        });
        bad_model("tls-in-ordinary-section","storage kind",[](auto& f){
            f.sections[1].relocations.clear(); f.symbols[1].type=SymbolType::Tls;
        });
        bad_model("ordinary-in-tls-section","storage kind",[](auto& f){
            f.sections[1].relocations.clear(); f.sections[1].kind=SectionKind::TlsData;
        });
        bad_model("absolute-tls-symbol","per-thread storage",[](auto& f){
            f.sections[1].relocations.clear(); f.symbols[1].type=SymbolType::Tls;
            f.symbols[1].section=kAbsoluteSection;
        });
        bad_model("ordinary-relocation-tls-symbol","storage kind",[](auto& f){
            f.symbols[1].type=SymbolType::Tls;f.symbols[1].section=kUndefinedSection;
        });
        numeric("abs32-exact",R_X86_64_32,UINT32_MAX,0,0,0,true,4,UINT32_MAX);
        numeric("abs32-range",R_X86_64_32,UINT32_MAX,1,0,0,false,4);
        numeric("abs32-negative",R_X86_64_32,0,-1,0,0,false,4);
        numeric("signed-abs32",R_X86_64_32S,0,-1,0,0,true,4,UINT64_MAX);
        numeric("signed-abs32-canonical",R_X86_64_32S,UINT64_MAX,0,0,0,true,4,UINT64_MAX);
        numeric("signed-abs32-range",R_X86_64_32S,INT32_MAX,1,0,0,false,4);
        numeric("pc32-negative",R_X86_64_PC32,4096,-4,4100,0,true,4,uint64_t(-8));
        numeric("pc32-range",R_X86_64_PC32,uint64_t(INT32_MAX)+1,0,0,0,false,4);
        numeric("pc32-minimum",R_X86_64_PC32,0,0,uint64_t(INT32_MAX)+1,0,true,4,uint64_t(INT32_MIN));
        numeric("pc32-below-minimum",R_X86_64_PC32,0,-1,uint64_t(INT32_MAX)+1,0,false,4);
        numeric("pc32-no-narrow-wrap",R_X86_64_PC32,UINT64_MAX,1,0,0,false,4);
        numeric("full-width-word",R_X86_64_64,42,-43,0,0,true,8,UINT64_MAX);
        numeric("gotpc32",R_X86_64_GOTPC32,5,4,4096,4100,true,4,8);
        numeric("gotoff64",R_X86_64_GOTOFF64,4200,0,0,4096,true,8,104);
        numeric("gotpcrel",R_X86_64_GOTPCREL,4200,-4,4096,0,true,4,100);
        numeric("pc16-overflow",R_X86_64_PC16,32768,0,0,0,false,2);
        numeric("pc8-overflow",R_X86_64_PC8,128,0,0,0,false,1);
        numeric("unsupported-number",R_I386_GOT,0,0,0,0,false,0);
        numeric("tls-offset-not-generic",R_X86_64_TPOFF32,0,0,0,0,false,4);
        numeric("tls-got-pcrel",R_X86_64_GOTTPOFF,4200,-4,4096,0,true,4,100);
        HeaderFixture fixture;
        require(fixture.valid(error),"valid-elf-header");
        bad_header("short-header","header extent",[](auto& h){h.header.pop_back();});
        bad_header("wrong-elf-type","identity",[](auto& h){h.header[16]=kEtRel;});
        bad_header("wrong-entry","identity",[](auto& h){h.header[24]^=1;});
        bad_header("rx-permissions","RX segment",[](auto& h){h.header[68]=7;});
        bad_header("rw-execute","RW segment",[](auto& h){h.header[64+2*56+4]=7;});
        bad_header("ro-address","readonly segment",[](auto& h){h.header[64+56+16]^=1;});
        bad_header("rw-file-size","RW segment",[](auto& h){h.header[64+2*56+32]=9;});
        bad_header("stack-execute","GNU stack",[](auto& h){h.header[64+3*56+4]=7;});
        bad_header("extra-file-extent","file extent",[](auto& h){++h.file_bytes;});
        bad_header("short-file-extent","RW segment",[](auto& h){--h.file_bytes;});
        HeaderFixture tls_header(true);
        require(tls_header.valid(error),"tls-header-valid");
        const auto reject_tls=[&](const char* name,auto edit) {
            HeaderFixture candidate(true);edit(candidate);
            require(!candidate.valid(error) &&
                error.find("PT_TLS")!=std::string::npos,name);
        };
        reject_tls("tls-header-permissions",[](auto& h){h.header[64+3*56+4]=6;});
        reject_tls("tls-header-address",[](auto& h){h.header[64+3*56+16]^=1;});
        reject_tls("tls-header-file-range",[](auto& h){
            h.layout.tls_file_bytes=5;h.header[64+3*56+32]=5;
        });
        reject_tls("tls-header-memory-range",[](auto& h){
            h.layout.tls_memory_bytes=73;h.header[64+3*56+40]=73;
        });
        reject_tls("tls-header-alignment",[](auto& h){h.layout.tls_align=3;h.header[64+3*56+48]=3;});
        std::cout << "S13_LINK_VALIDATION_UNIT_PASS cases=" << passed << '\n';
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << " FAILED\n"; return 1;
    }
}

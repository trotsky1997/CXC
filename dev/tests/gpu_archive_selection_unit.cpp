#include "../src/aarch64/link.h"
#include "../src/native/link/linker.h"
#include "../src/native/object/elf_object.h"
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace {
using Device=native::link::RelocationDevice;
using Report=native::link::ArchiveDeviceBatch;
using namespace native::object;
namespace fs=std::filesystem;
template<class T> void require(const T& value) { if(!static_cast<bool>(value)) std::abort(); }
bool ends(const std::string& value,const std::string& suffix) {
    return value.size()>=suffix.size() && value.compare(value.size()-suffix.size(),suffix.size(),suffix)==0;
}
struct Arena {
    fs::path root;
    Arena() {
        const auto stem="cxc-archive-unit-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
        for(unsigned i=0;i<1024;++i) {
            const auto trial=fs::temp_directory_path()/(stem+"-"+std::to_string(i));
            std::error_code error;
            if(fs::create_directory(trial,error)) { root=trial; return; }
        }
        std::abort();
    }
    ~Arena() { if(!root.empty()) { std::error_code error; fs::remove_all(root,error); } }
};
uint32_t symbol(ObjectFile& file,const std::string& name,Binding binding,uint32_t section,uint64_t value) {
    Symbol row; row.name=file.add_string(name); row.binding=binding; row.section=section; row.value=value;
    return file.add_symbol(row);
}
void references(ObjectFile& file,const std::vector<std::string>& names,bool weak=false) {
    if(names.empty()) return;
    const auto name=".data.refs."+std::to_string(file.sections.size());
    const auto data=file.add_section(name.c_str(),SectionKind::Data,8);
    file.sections[data].size=8*names.size(); file.sections[data].bytes.assign(8*names.size(),0xbb);
    for(std::size_t i=0;i<names.size();++i) {
        const auto imported=symbol(file,names[i],weak?Binding::Weak:Binding::Global,kUndefinedSection,0);
        file.sections[data].relocations.push_back({8*i,aarch64::Abs64,imported,0});
    }
}
ObjectFile entry(const std::vector<std::string>& names={"alpha"},bool weak=true) {
    ObjectFile file; file.path="entry.o"; file.architecture=target_model::Architecture::AArch64;
    const auto code=file.add_section(".text",SectionKind::Text,4);
    file.sections[code].bytes={0xc0,0x03,0x5f,0xd6}; file.sections[code].size=4;
    const auto start=symbol(file,"_start",Binding::Global,code,0); file.symbols[start].type=SymbolType::Function;
    references(file,names);
    if(weak) references(file,{"weak_provider"},true);
    return file;
}
ObjectFile definition(const std::string& name,uint64_t value,const std::vector<std::string>& imports={},Binding binding=Binding::Global) {
    ObjectFile file; file.architecture=target_model::Architecture::AArch64;
    symbol(file,name,binding,kAbsoluteSection,value); references(file,imports);
    return file;
}
struct Blob { std::string name; std::vector<uint8_t> bytes; std::vector<std::string> exports; };
Blob blob(const std::string& name,ObjectFile file,std::vector<std::string> exports) {
    Blob result{name,{},std::move(exports)}; encode_elf_object(file,result.bytes); return result;
}
std::vector<Blob> chain() {
    std::vector<Blob> files;
    // Physical member order differs from extraction order and query name order.
    files.push_back(blob("beta.o",definition("beta",0x401238,{"alpha"}),{"beta"}));
    files.push_back(blob("alpha.o",definition("alpha",0x401234,{"beta"}),{"alpha"}));
    files.push_back(blob("weak.o",definition("weak_provider",0x500000),{"weak_provider"}));
    files.push_back(blob("unused.o",definition("unused",0x600000),{"unused"}));
    return files;
}
void big(std::vector<uint8_t>& bytes,uint64_t value,unsigned width=4) {
    require(width==4 || width==8);
    for(unsigned i=0;i<width;++i) bytes.push_back(static_cast<uint8_t>(value>>(8*(width-1-i))));
}
void field(std::vector<uint8_t>& bytes,std::string value,std::size_t width) {
    require(value.size()<=width); value.resize(width,' '); bytes.insert(bytes.end(),value.begin(),value.end());
}
void member(std::vector<uint8_t>& archive,const std::string& name,const std::vector<uint8_t>& bytes) {
    field(archive,name,16); field(archive,"0",12); field(archive,"0",6); field(archive,"0",6);
    field(archive,"100644",8); field(archive,std::to_string(bytes.size()),10);
    archive.push_back('`'); archive.push_back('\n'); archive.insert(archive.end(),bytes.begin(),bytes.end());
    if(bytes.size()&1) archive.push_back('\n');
}
fs::path write_bytes(const fs::path& path,const std::vector<uint8_t>& bytes) {
    std::ofstream output(path,std::ios::binary); require(output.good());
    output.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())); require(output.good());
    return path;
}
fs::path write_archive(const fs::path& path,const std::vector<Blob>& files,bool indexed=true,bool corrupt_offset=false,
    unsigned index_width=4,uint64_t offset_bias=0) {
    require(index_width==4 || index_width==8);
    std::size_t count=0, spelling_bytes=0;
    for(const auto& file:files) for(const auto& name:file.exports) { ++count; spelling_bytes+=name.size()+1; }
    const auto table_size=index_width+index_width*count+spelling_bytes;
    std::vector<std::size_t> headers; auto next=std::size_t(8)+(indexed?60+table_size+(table_size&1):0);
    for(const auto& file:files) { headers.push_back(next); next+=60+file.bytes.size()+(file.bytes.size()&1); }
    if(index_width==4) require(count<=UINT32_MAX && next<=UINT32_MAX && offset_bias==0);
    std::vector<uint8_t> index;
    if(indexed) {
        big(index,count,index_width);
        for(std::size_t i=0;i<files.size();++i) for(const auto& name:files[i].exports) {
            (void)name; big(index,corrupt_offset?0:static_cast<uint64_t>(headers[i])+offset_bias,index_width);
        }
        for(const auto& file:files) for(const auto& name:file.exports) {
            index.insert(index.end(),name.begin(),name.end()); index.push_back(0);
        }
    }
    const std::string magic="!<arch>\n"; std::vector<uint8_t> bytes(magic.begin(),magic.end());
    if(indexed) member(bytes,index_width==8?"/SYM64/":"/",index);
    for(const auto& file:files) member(bytes,file.name+"/",file.bytes);
    return write_bytes(path,bytes);
}
fs::path write_index_archive(const fs::path& path,const std::vector<Blob>& files,
    const std::vector<std::pair<std::string,std::vector<uint8_t>>>& indexes) {
    const std::string magic="!<arch>\n"; std::vector<uint8_t> bytes(magic.begin(),magic.end());
    for(const auto& index:indexes) member(bytes,index.first,index.second);
    for(const auto& file:files) member(bytes,file.name+"/",file.bytes);
    return write_bytes(path,bytes);
}
bool select(const fs::path& path,std::vector<ObjectFile>& objects,Device device,Report& report,std::string& error) {
    return aarch64::read_input(path.string(),objects,error,false,device,&report);
}
std::vector<ObjectFile> requested(const std::vector<std::string>& names={"alpha"},bool weak=true) {
    std::vector<ObjectFile> files; files.push_back(entry(names,weak)); return files;
}
uint64_t word(const std::vector<uint8_t>& image,uint64_t offset,unsigned count) {
    require(offset<=image.size() && count<=image.size()-offset); uint64_t value=0;
    for(unsigned i=0;i<count;++i) value|=uint64_t(image[offset+i])<<(8*i);
    return value;
}
std::vector<uint8_t> image(const fs::path& file) {
    std::ifstream input(file,std::ios::binary); require(input.good());
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(input),{});
}
uint64_t data_word(const std::vector<uint8_t>& bytes,uint64_t relative) {
    require(bytes.size()>=64 && bytes[0]==0x7f && bytes[1]=='E' && word(bytes,18,2)==183);
    const auto table=word(bytes,32,8), stride=word(bytes,54,2), count=word(bytes,56,2);
    for(uint64_t i=0;i<count;++i) {
        const auto row=table+i*stride;
        if(word(bytes,row,4)!=1 || (word(bytes,row+4,4)&2)==0) continue;
        const auto offset=word(bytes,row+8,8), file_size=word(bytes,row+32,8), memory=word(bytes,row+40,8);
        require(relative<=memory && 8<=memory-relative); uint64_t value=0;
        for(unsigned byte=0;byte<8;++byte) if(relative+byte<file_size) value|=word(bytes,offset+relative+byte,1)<<(8*byte);
        return value;
    }
    std::abort();
}
}

int main() {
    Arena arena;
    for(unsigned index_width=4;index_width<=8;index_width+=4) {
    const auto library=write_archive(arena.root/(index_width==8?"libchain64.a":"libchain32.a"),chain(),true,false,index_width);
    {
        auto files=requested(); Report report; std::string error;
        require(select(library,files,Device::automatic,report,error));
        require(files.size()==3 && ends(files[1].path,"(alpha.o)") && ends(files[2].path,"(beta.o)"));
        require(report.archive && report.format==(index_width==8?"gnu64":"gnu32") && report.index_offset_bits==8*index_width);
        require(report.eligible && report.attempted && report.completed);
        require(report.candidates==4 && report.queries==2 && report.rounds==2 && report.selected_members==2);
        require(report.cpu_queries+report.gpu_queries==2 && report.original_cpu_queries==0);
#ifndef CXC_GPU_CUDA
        require(report.cpu_queries==2 && report.gpu_queries==0 && report.fallback);
#endif
        const auto output=arena.root/"archive-linked.elf"; native::LinkStats stats;
        require(native::link_executable(files,output.string(),error,&stats,native::Target::AArch64Linux,false,false,Device::automatic));
        const auto bytes=image(output);
        require(data_word(bytes,0)==0x401234 && data_word(bytes,8)==0); // Undefined weak never pulled weak.o.
        require(data_word(bytes,16)==0x401238 && data_word(bytes,24)==0x401234);
    }
    {
        auto files=requested(); Report report; std::string error;
        require(select(library,files,Device::cpu,report,error));
        require(files.size()==3 && ends(files[1].path,"(alpha.o)") && ends(files[2].path,"(beta.o)"));
        require(!report.attempted && report.cpu_queries==0 && report.gpu_queries==0 && report.original_cpu_queries==2);
        require(report.index_offset_bits==0); // Default CPU does not parse either index form.
    }
    {
        auto files=requested(); Report report; std::string error;
        const auto unindexed=write_archive(arena.root/"no-index.a",chain(),false);
        require(select(unindexed,files,Device::gpu,report,error));
        require(!report.eligible && !report.attempted && report.fallback && report.selected_members==2);
        require(report.format=="missing-index" && ends(files[1].path,"(alpha.o)"));
    }
    {
        auto files=requested(); Report report; std::string error;
        const auto broken=write_archive(arena.root/"bad-index.a",chain(),true,true,index_width);
        require(select(broken,files,Device::automatic,report,error));
        require(!report.eligible && report.fallback && report.reason.find("member header")!=std::string::npos);
        require(files.size()==3 && report.original_cpu_queries==2);
    }
    {
        std::vector<Blob> providers;
        // Only the later provider is in the ar table: duplicate decoded providers
        // still keep original physical input-order selection, without a device comparison.
        providers.push_back(blob("weak-first.o",definition("alpha",0x401234,{},Binding::Weak),{}));
        providers.push_back(blob("strong-later.o",definition("alpha",0x500000),{"alpha"}));
        const auto archive=write_archive(arena.root/"duplicates.a",providers,true,false,index_width);
        auto files=requested({"alpha"},false); Report report; std::string error;
        require(select(archive,files,Device::automatic,report,error));
        require(!report.eligible && !report.attempted && report.fallback && report.selected_members==1);
        require(files.size()==2 && ends(files[1].path,"(weak-first.o)"));
    }
    {
        ObjectFile both=definition("alpha",0x401234); symbol(both,"beta",Binding::Global,kAbsoluteSection,0x401238);
        std::vector<Blob> members; members.push_back(blob("both.o",std::move(both),{"alpha","beta"}));
        const auto archive=write_archive(arena.root/"same-member.a",members,true,false,index_width);
        auto files=requested({"alpha","beta"},false); Report report; std::string error;
        require(select(archive,files,Device::automatic,report,error));
        require(report.queries==2 && report.rounds==1 && report.selected_members==1 && files.size()==2);
    }
    {
        std::vector<Blob> members;
        members.push_back(blob("alpha.o",definition("alpha",0x401234),{"alpha"}));
        members.push_back(blob("beta.o",definition("beta",0x401238),{}));
        const auto archive=write_archive(arena.root/"partial-index.a",members,true,false,index_width);
        auto files=requested({"alpha","beta"},false); Report report; std::string error;
        require(select(archive,files,Device::automatic,report,error));
        require(report.eligible && report.attempted && report.completed && report.queries==1 && report.original_cpu_queries==1);
        require(report.selected_members==2 && files.size()==3 && ends(files[1].path,"(alpha.o)") && ends(files[2].path,"(beta.o)"));
    }
    {
        auto files=requested(); Report first,second; std::string error;
        require(select(library,files,Device::automatic,first,error));
        ObjectFile late; late.path="late.o"; late.architecture=target_model::Architecture::AArch64;
        references(late,{"unused"}); files.push_back(std::move(late));
        require(select(library,files,Device::automatic,second,error));
        require(files.size()==5 && ends(files.back().path,"(unused.o)"));
        require(second.queries==1 && second.selected_members==1 && second.rounds==1);
    }
    {
        std::vector<Blob> members; members.push_back(blob("main.o",definition("main",0x401234),{"main"}));
        const auto archive=write_archive(arena.root/"main.a",members,true,false,index_width);
        std::vector<ObjectFile> files; Report report; std::string error;
        require(select(archive,files,Device::automatic,report,error));
        require(files.size()==1 && ends(files[0].path,"(main.o)") && report.selected_members==1 && report.queries==1);
    }
    {
        auto files=requested({"absent"},false); Report report; std::string error;
        require(select(library,files,Device::automatic,report,error));
        require(report.eligible && !report.attempted && report.completed && report.selected_members==0 && files.size()==1);
        require(report.original_cpu_queries==1);
        native::LinkStats stats;
        require(!native::link_executable(files,(arena.root/"missing.elf").string(),error,&stats,native::Target::AArch64Linux,false,false,Device::automatic));
        require(error.find("undefined symbol: absent")!=std::string::npos);
    }
    {
        auto alpha=definition("alpha",0x401234), beta=definition("beta",0x401238);
        for(unsigned index=0;index<2;++index) {
            auto& file=index==0?alpha:beta;
            const auto section=file.add_section(".rodata.shared",SectionKind::Rodata,8);
            file.sections[section].bytes.assign(8,static_cast<uint8_t>(index+1)); file.sections[section].size=8;
            const auto signature=symbol(file,"shared-group",Binding::Weak,section,0);
            file.groups.push_back(Group{signature,{section}});
            if(index!=0) {
                const auto missing=symbol(file,"discarded-missing",Binding::Global,kUndefinedSection,0);
                file.sections[section].relocations.push_back({0,aarch64::Abs64,missing,0});
            }
        }
        std::vector<Blob> members;
        members.push_back(blob("alpha.o",std::move(alpha),{"alpha","shared-group"}));
        members.push_back(blob("beta.o",std::move(beta),{"beta","shared-group"}));
        const auto archive=write_archive(arena.root/"comdat.a",members,true,false,index_width);
        auto files=requested({"alpha","beta"},false); Report report; std::string error;
        require(select(archive,files,Device::automatic,report,error));
        require(!report.eligible && report.fallback && report.selected_members==2);
        native::LinkStats stats; const auto output=arena.root/"comdat.elf";
        require(native::link_executable(files,output.string(),error,&stats,native::Target::AArch64Linux,false,false,Device::automatic));
        const auto bytes=image(output); require(data_word(bytes,0)==0x401234 && data_word(bytes,8)==0x401238);
    }
#ifndef CXC_GPU_CUDA
    {
        auto files=requested(); Report report; std::string error;
        require(!select(library,files,Device::gpu,report,error));
        require(error.find("GPU archive lookup stage: GPU archive lookup backend unavailable")!=std::string::npos);
        require(report.attempted && !report.completed && report.selected_members==0 && files.size()==1);
    }
#else
    {
        auto files=requested(); Report report; std::string error;
        require(select(library,files,Device::gpu,report,error));
        require(report.completed && report.gpu_queries==2 && report.cpu_queries==0 && !report.fallback);
        require(report.selected_members==2 && ends(files[1].path,"(alpha.o)") && ends(files[2].path,"(beta.o)"));
    }
#endif
    }
    {
        // The high half must not be truncated to the real small member offset.
        // This archive names unavailable >4GiB headers without allocating a giant fixture.
        const auto archive=write_archive(arena.root/"wide-unavailable-header.a",chain(),true,false,8,UINT64_C(0x100000000));
        auto files=requested(); Report report; std::string error;
        require(select(archive,files,Device::automatic,report,error));
        require(report.format=="gnu64" && report.index_offset_bits==64 && !report.eligible && !report.attempted && report.fallback);
        require(report.reason.find("unavailable member header")!=std::string::npos && report.original_cpu_queries==2);
        require(files.size()==3 && ends(files[1].path,"(alpha.o)") && ends(files[2].path,"(beta.o)"));
    }
    {
        // Count is 64 bits too: a high count word must not become count==1.
        std::vector<uint8_t> table; big(table,UINT64_C(0x100000001),8); big(table,84,8);
        table.insert(table.end(),{'a','l','p','h','a',0});
        const auto archive=write_index_archive(arena.root/"wide-count.a",chain(),{{"/SYM64/",table}});
        auto files=requested(); Report report; std::string error;
        require(select(archive,files,Device::automatic,report,error));
        require(report.format=="gnu64" && report.index_offset_bits==64 && !report.eligible && !report.attempted);
        require(report.reason.find("GNU64 archive index offsets are truncated")!=std::string::npos && report.selected_members==2);
    }
    {
        const auto archive=write_index_archive(arena.root/"short-wide-index.a",chain(),{{"/SYM64/",{0,0,0,0}}});
        auto files=requested(); Report report; std::string error;
        require(select(archive,files,Device::automatic,report,error));
        require(report.index_offset_bits==64 && !report.eligible && report.fallback);
        require(report.reason.find("GNU64 archive symbol index is truncated")!=std::string::npos && report.selected_members==2);
    }
    {
        std::vector<uint8_t> empty32,empty64; big(empty32,0,4); big(empty64,0,8);
        const auto archive=write_index_archive(arena.root/"mixed-indexes.a",chain(),{{"/SYM64/",empty64},{"/",empty32}});
        auto files=requested(); Report report; std::string error;
        require(select(archive,files,Device::automatic,report,error));
        require(!report.eligible && !report.attempted && report.fallback && report.selected_members==2);
        require(report.reason.find("multiple archive symbol indexes")!=std::string::npos);
    }
}

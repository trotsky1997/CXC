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
using namespace native::object;
namespace fs=std::filesystem;
template<class T> void require(const T& value) { if(!static_cast<bool>(value)) std::abort(); }
struct Arena {
    fs::path directory;
    Arena() {
        const auto stem="cxc-native-linker-unit-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
        for(unsigned i=0;i<1024;++i) {
            auto candidate=fs::temp_directory_path()/(stem+"-"+std::to_string(i));
            std::error_code error;
            if(fs::create_directory(candidate,error)) { directory=std::move(candidate); return; }
        }
        std::abort();
    }
    ~Arena() { if(!directory.empty()) { std::error_code error; fs::remove_all(directory,error); } }
};
uint32_t symbol(ObjectFile& file,const char* name,Binding binding,uint32_t section,uint64_t value,SymbolType type=SymbolType::Object) {
    Symbol entry; entry.name=file.add_string(std::string(name)); entry.binding=binding; entry.section=section; entry.value=value; entry.type=type;
    return file.add_symbol(entry);
}
struct Fixture {
    std::vector<ObjectFile> objects;
    uint32_t text{},data{},target{},other{};
    Fixture() {
        objects.emplace_back(); auto& file=objects.back(); file.path="device-input.o";
        text=file.add_section(".text",SectionKind::Text,16);
        file.sections[text].bytes={0xe8,0,0,0,0,0xc3}; file.sections[text].size=6;
        data=file.add_section(".data",SectionKind::Data,8);
        file.sections[data].bytes.assign(16,0xaa); file.sections[data].size=16;
        symbol(file,"_start",Binding::Global,text,0,SymbolType::Function);
        target=symbol(file,"target",Binding::Weak,kAbsoluteSection,0x600000);
        other=symbol(file,"other",Binding::Local,kAbsoluteSection,UINT64_C(0x1122334455667788));
        file.sections[text].relocations.push_back({1,R_X86_64_PLT32,target,-4});
        // Intentionally unordered; the numeric stage owns ordering of independent patches.
        file.sections[data].relocations.push_back({8,R_X86_64_64,other,0});
        file.sections[data].relocations.push_back({0,R_X86_64_64,target,0});
        objects.emplace_back(); objects.back().path="strong-definition.o";
        symbol(objects.back(),"target",Binding::Global,kAbsoluteSection,0x401234);
    }
};
struct Segment { uint64_t offset{},address{},file_size{},memory_size{}; };
uint64_t word(const std::vector<uint8_t>& bytes,uint64_t offset,unsigned count) {
    require(offset<=bytes.size() && count<=bytes.size()-offset); uint64_t value=0;
    for(unsigned i=0;i<count;++i) value|=uint64_t(bytes[offset+i])<<(8*i);
    return value;
}
Segment segment(const std::vector<uint8_t>& image,uint32_t flag) {
    require(image.size()>=64 && image[0]==0x7f && image[1]=='E' && image[2]=='L' && image[3]=='F');
    const auto table=word(image,32,8), stride=word(image,54,2), count=word(image,56,2);
    for(uint64_t i=0;i<count;++i) {
        const auto row=table+i*stride;
        if(word(image,row,4)==1 && (word(image,row+4,4)&flag)!=0)
            return {word(image,row+8,8),word(image,row+16,8),word(image,row+32,8),word(image,row+40,8)};
    }
    std::abort();
}
uint64_t memory_word(const std::vector<uint8_t>& image,const Segment& segment,uint64_t offset,unsigned count) {
    require(offset<=segment.memory_size && count<=segment.memory_size-offset); uint64_t value=0;
    for(unsigned i=0;i<count;++i) if(offset+i<segment.file_size) value|=word(image,segment.offset+offset+i,1)<<(8*i);
    return value;
}
std::vector<uint8_t> bytes(const fs::path& path) {
    std::ifstream input(path,std::ios::binary); require(input.good());
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(input),{});
}
bool run(Fixture& fixture,const fs::path& output,Device device,native::LinkStats& stats,std::string& error) {
    return native::link_executable(fixture.objects,output.string(),error,&stats,native::Target::Linux,false,false,device);
}
const native::DeviceRelocationBatch& report(const native::LinkStats& stats,const char* section) {
    for(const auto& item:stats.device_batches) if(item.section==section) return item;
    std::abort();
}
}

int main() {
    Arena arena;
    {
        Fixture fixture; native::LinkStats stats; std::string error; const auto output=arena.directory/"automatic.elf";
        require(run(fixture,output,Device::automatic,stats,error));
        const auto image=bytes(output); const auto text=segment(image,1), data=segment(image,2);
        require(memory_word(image,data,0,8)==0x401234); // Existing strong-over-weak symbol selection.
        require(memory_word(image,data,8,8)==UINT64_C(0x1122334455667788));
        const auto entry=word(image,24,8);
        const auto relative=static_cast<uint32_t>(int64_t(0x401234)-4-int64_t(entry+1));
        require(memory_word(image,text,entry-text.address+1,4)==relative);
        require(stats.device_batches.size()==2 && stats.device_relocation_cpu+stats.device_relocation_gpu==3);
        require(report(stats,".data").eligible && report(stats,".data").attempted && report(stats,".data").completed);
        require(stats.device_symbol_batch.eligible && stats.device_symbol_batch.attempted && stats.device_symbol_batch.completed);
        require(stats.device_symbol_batch.objects==2 && stats.device_symbol_batch.names==2 && stats.device_symbol_candidates==5);
        require(stats.device_symbol_cpu+stats.device_symbol_gpu==2);
#ifndef CXC_GPU_CUDA
        require(stats.device_relocation_cpu==3 && stats.device_relocation_gpu==0);
        require(report(stats,".text").fallback && report(stats,".text").used==Device::cpu);
        require(stats.device_symbol_cpu==2 && stats.device_symbol_gpu==0 && stats.device_symbol_batch.fallback);
#endif
    }
    {
        Fixture fixture; native::LinkStats stats; std::string error;
        require(run(fixture,arena.directory/"ordinary-cpu.elf",Device::cpu,stats,error));
        require(stats.device_batches.empty() && stats.device_relocation_cpu==0 && stats.device_relocation_gpu==0);
        require(!stats.device_symbol_batch.attempted && stats.device_symbol_cpu==0 && stats.device_symbol_gpu==0 && stats.device_symbol_candidates==0);
    }
    {
        // Exercise the same ELF reader that the driver's ordinary .o input uses.
        Fixture fixture; std::vector<ObjectFile> loaded; std::string error;
        for(std::size_t i=0;i<fixture.objects.size();++i) {
            const auto input=arena.directory/("input-"+std::to_string(i)+".o");
            require(write_elf_object(fixture.objects[i],input.string(),error));
            loaded.emplace_back(); require(read_elf_object(input.string(),loaded.back(),error));
        }
        fixture.objects=std::move(loaded); native::LinkStats stats; const auto output=arena.directory/"loaded-inputs.elf";
        require(run(fixture,output,Device::automatic,stats,error));
        const auto image=bytes(output); const auto data=segment(image,2);
        require(memory_word(image,data,0,8)==0x401234);
        require(memory_word(image,data,8,8)==UINT64_C(0x1122334455667788));
        require(report(stats,".data").eligible && report(stats,".data").completed);
    }
    {
        Fixture fixture; fixture.objects.pop_back();
        auto& file=fixture.objects[0]; file.sections[fixture.text].relocations.clear();
        file.symbols[fixture.target].section=kUndefinedSection;
        native::LinkStats stats; std::string error; const auto output=arena.directory/"undefined-weak.elf";
        require(run(fixture,output,Device::automatic,stats,error));
        const auto image=bytes(output); require(memory_word(image,segment(image,2),0,8)==0);
        require(report(stats,".data").eligible && report(stats,".data").completed);
    }
    {
        Fixture fixture; auto& first=fixture.objects[0].symbols[fixture.target];
        first.binding=Binding::Global; first.section=kCommonSection; first.value=16; first.size=8;
        auto& second=fixture.objects[1].symbols[1]; second.section=kCommonSection; second.value=64; second.size=32;
        native::LinkStats stats; std::string error; const auto output=arena.directory/"merged-common.elf";
        require(run(fixture,output,Device::automatic,stats,error));
        const auto image=bytes(output); const auto data=segment(image,2); const auto address=memory_word(image,data,0,8);
        require(address%64==0 && address>=data.address+data.file_size && address+32<=data.address+data.memory_size);
        require(report(stats,".data").eligible && report(stats,".data").completed);
    }
    {
        Fixture fixture;
        for(std::size_t i=0;i<fixture.objects.size();++i) {
            auto& file=fixture.objects[i]; const auto member=file.add_section(i==0?".rodata.kept":".rodata.discarded",SectionKind::Rodata,8);
            file.sections[member].bytes.assign(8,static_cast<uint8_t>(i+1)); file.sections[member].size=8;
            const auto signature=symbol(file,"group-signature",Binding::Weak,member,0);
            file.groups.push_back(Group{signature,{member}});
            if(i!=0) {
                const auto unused=symbol(file,"discarded-undefined",Binding::Global,kUndefinedSection,0);
                file.sections[member].relocations.push_back({0,R_X86_64_64,unused,0});
            }
        }
        native::LinkStats stats; std::string error; const auto output=arena.directory/"comdat.elf";
        require(run(fixture,output,Device::automatic,stats,error));
        const auto image=bytes(output); require(memory_word(image,segment(image,2),0,8)==0x401234);
        for(const auto& item:stats.device_batches) require(item.section!=".rodata.discarded");
        require(stats.device_symbol_batch.names==4 && stats.device_symbol_batch.completed);
    }
    {
        Fixture fixture; fixture.objects[0].symbols[fixture.target].binding=Binding::Global;
        native::LinkStats stats; std::string error;
        require(!run(fixture,arena.directory/"duplicate-symbol.elf",Device::automatic,stats,error));
        require(error.find("duplicate symbol: target")!=std::string::npos && stats.device_batches.empty());
    }
    {
        Fixture fixture; fixture.objects.pop_back(); auto& target=fixture.objects[0].symbols[fixture.target];
        target.binding=Binding::Global; target.section=kUndefinedSection;
        native::LinkStats stats; std::string error;
        require(!run(fixture,arena.directory/"undefined-strong.elf",Device::automatic,stats,error));
        require(error.find("undefined symbol: target")!=std::string::npos && stats.device_batches.empty());
        require(stats.device_symbol_batch.completed && stats.device_symbol_cpu+stats.device_symbol_gpu==2);
    }
    {
        Fixture fixture; fixture.objects.pop_back(); auto& first=fixture.objects[0];
        first.symbols[fixture.target].binding=Binding::Global; first.symbols[fixture.target].section=kUndefinedSection;
        first.sections[fixture.text].relocations.clear(); first.sections[fixture.data].relocations.resize(1);
        for(unsigned i=0;i<2;++i) {
            fixture.objects.emplace_back(); auto& reference=fixture.objects.back();
            reference.path=i==0?"first-real-reference.o":"later-reference.o";
            const auto section=reference.add_section(".data",SectionKind::Data,8);
            reference.sections[section].bytes.assign(8,0); reference.sections[section].size=8;
            const auto target=symbol(reference,"target",Binding::Global,kUndefinedSection,0);
            reference.sections[section].relocations.push_back({0,R_X86_64_64,target,0});
        }
        native::LinkStats stats; std::string error;
        require(!run(fixture,arena.directory/"first-actual-reference.elf",Device::automatic,stats,error));
        require(error.find("undefined symbol: target")!=std::string::npos && error.find("first-real-reference.o")!=std::string::npos);
        require(stats.device_symbol_batch.completed && stats.device_batches.empty());
    }
    {
        Fixture fixture; fixture.objects[1].symbols[1].binding=Binding::Weak;
        native::LinkStats stats; std::string error; const auto output=arena.directory/"first-weak.elf";
        require(run(fixture,output,Device::automatic,stats,error));
        const auto image=bytes(output); require(memory_word(image,segment(image,2),0,8)==0x600000);
        require(stats.device_symbol_batch.completed && stats.device_symbol_batch.names==2);
    }
    {
        Fixture fixture; auto& first=fixture.objects[0].symbols[fixture.target];
        first.section=kCommonSection; first.value=16; first.size=64;
        native::LinkStats stats; std::string error; const auto output=arena.directory/"strong-over-common.elf";
        require(run(fixture,output,Device::automatic,stats,error));
        const auto image=bytes(output); require(memory_word(image,segment(image,2),0,8)==0x401234);
    }
    {
        Fixture fixture; auto& common=fixture.objects[1].symbols[1];
        common.section=kCommonSection; common.value=32; common.size=32;
        native::LinkStats stats; std::string error; const auto output=arena.directory/"common-over-weak.elf";
        require(run(fixture,output,Device::automatic,stats,error));
        const auto image=bytes(output); const auto data=segment(image,2); const auto selected=memory_word(image,data,0,8);
        require(selected%32==0 && selected>=data.address+data.file_size && selected+32<=data.address+data.memory_size);
    }
    {
        Fixture fixture;
        auto& first=fixture.objects[0].symbols[fixture.target]; first.section=kCommonSection; first.value=0; first.size=8;
        auto& second=fixture.objects[1].symbols[1]; second.section=kCommonSection; second.value=0; second.size=32;
        native::LinkStats stats; std::string error; const auto output=arena.directory/"zero-common-alignment.elf";
        require(run(fixture,output,Device::automatic,stats,error));
        const auto image=bytes(output); const auto data=segment(image,2); const auto selected=memory_word(image,data,0,8);
        require(selected>=data.address+data.file_size && selected+32<=data.address+data.memory_size);
        require(stats.device_symbol_batch.eligible && stats.device_symbol_batch.completed);
    }
    {
        Fixture fixture; auto& ignored=fixture.objects[0].symbols[fixture.target];
        ignored.section=kCommonSection; ignored.value=3; ignored.size=16;
        native::LinkStats stats; std::string error; const auto output=arena.directory/"unsupported-symbol-shape.elf";
        require(run(fixture,output,Device::automatic,stats,error)); // The later strong definition still wins.
        const auto image=bytes(output); require(memory_word(image,segment(image,2),0,8)==0x401234);
        require(!stats.device_symbol_batch.eligible && !stats.device_symbol_batch.attempted && stats.device_symbol_batch.fallback);
        require(stats.device_symbol_cpu==0 && stats.device_symbol_gpu==0 && stats.device_symbol_fallbacks==1);
        require(stats.device_symbol_batch.reason.find("common alignment")!=std::string::npos);
    }
    {
        Fixture fixture;
        symbol(fixture.objects[0],"unused-strong-declaration",Binding::Global,kUndefinedSection,0);
        native::LinkStats stats; std::string error;
        require(run(fixture,arena.directory/"unused-extern.elf",Device::automatic,stats,error));
        require(stats.device_symbol_batch.names==3 && stats.device_symbol_batch.completed);
    }
    {
        Fixture fixture;
        symbol(fixture.objects[0],"early-conflict",Binding::Global,kAbsoluteSection,1);
        symbol(fixture.objects[1],"early-conflict",Binding::Global,kAbsoluteSection,2);
        fixture.objects.emplace_back(); fixture.objects.back().path="later-conflict.o";
        symbol(fixture.objects.back(),"target",Binding::Global,kAbsoluteSection,3);
        native::LinkStats stats; std::string error;
        require(!run(fixture,arena.directory/"conflict-order.elf",Device::automatic,stats,error));
        require(error=="duplicate symbol: early-conflict (defined in device-input.o and strong-definition.o)");
        require(stats.device_symbol_batch.completed && stats.device_batches.empty());
    }
    {
        Fixture fixture; auto& file=fixture.objects[0];
        const auto base=symbol(file,"_GLOBAL_OFFSET_TABLE_",Binding::Global,kUndefinedSection,0);
        auto& data=file.sections[fixture.data]; data.bytes.resize(24); data.size=24;
        data.relocations.push_back({16,R_X86_64_64,base,0});
        native::LinkStats stats; std::string error; const auto output=arena.directory/"linker-defined-symbol.elf";
        require(run(fixture,output,Device::automatic,stats,error));
        const auto image=bytes(output); const auto segment_data=segment(image,2);
        require(memory_word(image,segment_data,16,8)==segment_data.address+24);
        require(stats.device_symbol_batch.names==3 && stats.device_symbol_batch.completed);
    }
    {
        Fixture fixture; auto& file=fixture.objects[0];
        const auto system=symbol(file,"__cppgm_mmap",Binding::Global,kUndefinedSection,0);
        auto& data=file.sections[fixture.data]; data.bytes.resize(24); data.size=24;
        data.relocations.push_back({16,R_X86_64_64,system,0});
        native::LinkStats stats; std::string error; const auto output=arena.directory/"runtime-appended-member.elf";
        require(native::link_executable(fixture.objects,output.string(),error,&stats,native::Target::Linux,false,true,Device::automatic));
        require(fixture.objects.size()>2 && stats.device_symbol_batch.objects==2 && stats.device_symbol_batch.names==3);
        const auto image=bytes(output); const auto text=segment(image,1); const auto address=memory_word(image,segment(image,2),16,8);
        require(address>=text.address && address<text.address+text.memory_size);
        require(stats.device_symbol_cpu+stats.device_symbol_gpu==3); // Appended runtime names are not batched again.
    }
    {
        Fixture fixture; auto& data=fixture.objects[0].sections[fixture.data];
        data.relocations={{0,R_X86_64_64,fixture.target,0},{4,R_X86_64_PC32,fixture.target,0}};
        native::LinkStats stats; std::string error; const auto output=arena.directory/"overlap.elf";
        require(run(fixture,output,Device::automatic,stats,error));
        const auto image=bytes(output); const auto location=segment(image,2);
        require(memory_word(image,location,0,4)==0x401234);
        require(memory_word(image,location,4,4)==static_cast<uint32_t>(int64_t(0x401234)-int64_t(location.address+4)));
        require(!report(stats,".data").eligible && !report(stats,".data").attempted && report(stats,".data").fallback);
        require(report(stats,".data").reason.find("overlapping")!=std::string::npos);
    }
    {
        Fixture fixture; fixture.objects[0].sections[fixture.text].relocations[0].type=R_X86_64_GOTPCREL;
        native::LinkStats stats; std::string error; const auto output=arena.directory/"got.elf";
        require(run(fixture,output,Device::automatic,stats,error));
        const auto image=bytes(output); const auto text=segment(image,1), data=segment(image,2);
        require(memory_word(image,data,16,8)==0x401234); // The original linker still owns the GOT slot.
        const auto entry=word(image,24,8);
        require(memory_word(image,text,entry-text.address+1,4)==static_cast<uint32_t>(int64_t(data.address+16)-4-int64_t(entry+1)));
        require(!report(stats,".text").eligible && report(stats,".text").fallback);
        require(report(stats,".data").eligible);
    }
    {
        Fixture fixture; auto& data=fixture.objects[0].sections[fixture.data];
        data.relocations[1]={0,R_X86_64_64,0,-1};
        native::LinkStats stats; std::string error; const auto output=arena.directory/"wrap.elf";
        require(run(fixture,output,Device::automatic,stats,error));
        const auto image=bytes(output); require(memory_word(image,segment(image,2),0,8)==UINT64_MAX);
        require(report(stats,".data").reason.find("modular wrap")!=std::string::npos && report(stats,".data").fallback);
    }
    {
        Fixture fixture; fixture.objects[0].sections[fixture.text].relocations.clear();
        fixture.objects[0].sections[fixture.data].relocations[1].type=R_X86_64_32;
        native::LinkStats stats; std::string error;
        require(run(fixture,arena.directory/"unsupported-relocation.elf",Device::automatic,stats,error));
        require(stats.device_relocation_gpu==0 && !report(stats,".data").eligible && report(stats,".data").completed);
    }
    {
        Fixture fixture; fixture.objects[1].symbols[1].value=UINT64_C(0x100000000);
        native::LinkStats stats; std::string error;
        require(!run(fixture,arena.directory/"range-error.elf",Device::automatic,stats,error));
        require(error.find("relocation value out of range for target")!=std::string::npos);
    }
    {
        Fixture fixture; fixture.objects[0].sections[fixture.data].relocations[1].offset=12;
        native::LinkStats stats; std::string error;
        require(!run(fixture,arena.directory/"bounds-error.elf",Device::automatic,stats,error));
        require(error=="device-input.o: relocation outside its section");
    }
    {
        Fixture fixture; fixture.objects[0].sections[fixture.text].relocations.clear();
        fixture.objects[1].symbols[1].value=UINT64_C(0x10000000000)+0x1234;
        fixture.objects[0].sections[fixture.data].relocations={{0,R_X86_64_PC64,fixture.target,0},{8,R_X86_64_64,fixture.other,0}};
        native::LinkStats stats; std::string error; const auto output=arena.directory/"pc64-positive.elf";
#ifdef CXC_GPU_CUDA
        require(run(fixture,output,Device::gpu,stats,error));
        require(stats.device_relocation_pc64_gpu==1 && stats.device_relocation_pc64_cpu==0);
#else
        require(run(fixture,output,Device::automatic,stats,error));
#endif
        const auto image=bytes(output); const auto data=segment(image,2);
        require(memory_word(image,data,0,8)==UINT64_C(0x10000000000)+0x1234-data.address);
        require(memory_word(image,data,8,8)==UINT64_C(0x1122334455667788));
        require(report(stats,".data").pc_relative64==1 && report(stats,".data").attempted && report(stats,".data").completed);
        require(stats.device_relocation_pc64_cpu+stats.device_relocation_pc64_gpu==1);
    }
    {
        Fixture fixture; fixture.objects[0].sections[fixture.text].relocations.clear();
        fixture.objects[1].symbols[1].value=16;
        fixture.objects[0].sections[fixture.data].relocations={{0,R_X86_64_PC64,fixture.target,0},{8,R_X86_64_64,fixture.other,0}};
        native::LinkStats stats; std::string error; const auto output=arena.directory/"pc64-negative.elf";
        require(run(fixture,output,Device::automatic,stats,error));
        const auto image=bytes(output); const auto data=segment(image,2);
        require(memory_word(image,data,0,8)==UINT64_C(16)-data.address);
        require(stats.device_relocation_pc64_cpu+stats.device_relocation_pc64_gpu==1);
    }
    {
        Fixture fixture; fixture.objects[0].sections[fixture.text].relocations.clear();
        fixture.objects[0].sections[fixture.data].relocations={{0,R_X86_64_PC64,0,-1},{8,R_X86_64_64,fixture.other,0}};
        native::LinkStats stats; std::string error; const auto output=arena.directory/"pc64-addend-wrap.elf";
        require(run(fixture,output,Device::automatic,stats,error));
        const auto image=bytes(output); const auto data=segment(image,2);
        require(memory_word(image,data,0,8)==UINT64_MAX-data.address);
        require(!report(stats,".data").attempted && report(stats,".data").reason.find("modular wrap")!=std::string::npos);
        require(stats.device_relocation_pc64_cpu==0 && stats.device_relocation_pc64_gpu==0);
    }
#ifndef CXC_GPU_CUDA
    {
        Fixture fixture; native::LinkStats stats; std::string error;
        require(!run(fixture,arena.directory/"gpu-required.elf",Device::gpu,stats,error));
        require(error.find("GPU symbol stage:")!=std::string::npos);
        require(stats.device_symbol_batch.attempted && !stats.device_symbol_batch.completed && stats.device_batches.empty());
    }
#endif
#ifdef CXC_GPU_CUDA
    {
        Fixture fixture; native::LinkStats stats; std::string error; const auto output=arena.directory/"actual-gpu.elf";
        require(run(fixture,output,Device::gpu,stats,error));
        require(stats.device_relocation_gpu==3 && stats.device_relocation_cpu==0);
        require(stats.device_symbol_gpu==2 && stats.device_symbol_cpu==0 && !stats.device_symbol_batch.fallback);
        const auto image=bytes(output); require(memory_word(image,segment(image,2),0,8)==0x401234);
    }
#endif
}

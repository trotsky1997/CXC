#include "../src/native/link/linker.h"
#include "../src/native/object/elf_object.h"
#include "../src/aarch64/link.h"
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
        const auto stem="cxc-aarch64-linker-unit-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
        for(unsigned i=0;i<1024;++i) {
            const auto candidate=fs::temp_directory_path()/(stem+"-"+std::to_string(i));
            std::error_code error;
            if(fs::create_directory(candidate,error)) { directory=candidate; return; }
        }
        std::abort();
    }
    ~Arena() { if(!directory.empty()) { std::error_code error; fs::remove_all(directory,error); } }
};
uint32_t symbol(ObjectFile& file,const char* name,Binding binding,uint32_t section,uint64_t value,SymbolType type=SymbolType::Object) {
    Symbol entry; entry.name=file.add_string(std::string(name)); entry.binding=binding;
    entry.section=section; entry.value=value; entry.type=type;
    return file.add_symbol(entry);
}
struct Fixture {
    std::vector<ObjectFile> objects;
    uint32_t text{},data{},target{},other{};
    Fixture() {
        objects.emplace_back(); auto& file=objects.back(); file.path="aarch64-input.o";
        file.architecture=target_model::Architecture::AArch64;
        text=file.add_section(".text",SectionKind::Text,4);
        // b entry_return; ret. These bytes are written, never executed by the unit.
        file.sections[text].bytes={0,0,0,0x14,0xc0,0x03,0x5f,0xd6}; file.sections[text].size=8;
        data=file.add_section(".data",SectionKind::Data,8);
        file.sections[data].bytes.assign(24,0xaa); file.sections[data].size=24;
        symbol(file,"_start",Binding::Global,text,0,SymbolType::Function);
        target=symbol(file,"target",Binding::Weak,kAbsoluteSection,0x600000);
        other=symbol(file,"other",Binding::Local,kAbsoluteSection,UINT64_C(0x1122334455667788));
        const auto branch=symbol(file,"entry_return",Binding::Local,text,4,SymbolType::Function);
        file.sections[text].relocations.push_back({0,aarch64::Jump26,branch,0});
        // Independent records are deliberately not in output-offset order.
        file.sections[data].relocations={{16,aarch64::Abs64,other,0},
            {0,aarch64::Abs64,target,0},{8,aarch64::Prel32,target,-4}};
        objects.emplace_back(); auto& definitions=objects.back(); definitions.path="aarch64-definition.o";
        definitions.architecture=target_model::Architecture::AArch64;
        symbol(definitions,"target",Binding::Global,kAbsoluteSection,0x401234);
    }
};
uint64_t word(const std::vector<uint8_t>& image,uint64_t offset,unsigned count) {
    require(offset<=image.size() && count<=image.size()-offset); uint64_t value=0;
    for(unsigned i=0;i<count;++i) value|=uint64_t(image[offset+i])<<(8*i);
    return value;
}
struct Segment { uint64_t offset{},address{},file_size{},memory_size{}; };
Segment segment(const std::vector<uint8_t>& image,uint32_t flag) {
    require(image.size()>=64 && image[0]==0x7f && image[1]=='E' && image[2]=='L' && image[3]=='F' && image[5]==1);
    require(word(image,18,2)==183); // EM_AARCH64, regardless of the host running the unit.
    const auto table=word(image,32,8),stride=word(image,54,2),count=word(image,56,2);
    for(uint64_t i=0;i<count;++i) {
        const auto row=table+i*stride;
        if(word(image,row,4)==1 && (word(image,row+4,4)&flag)!=0)
            return {word(image,row+8,8),word(image,row+16,8),word(image,row+32,8),word(image,row+40,8)};
    }
    std::abort();
}
uint64_t memory_word(const std::vector<uint8_t>& image,const Segment& section,uint64_t offset,unsigned count) {
    require(offset<=section.memory_size && count<=section.memory_size-offset); uint64_t value=0;
    for(unsigned i=0;i<count;++i) if(offset+i<section.file_size) value|=word(image,section.offset+offset+i,1)<<(8*i);
    return value;
}
std::vector<uint8_t> bytes(const fs::path& path) {
    std::ifstream input(path,std::ios::binary); require(input.good());
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(input),{});
}
bool run(Fixture& fixture,const fs::path& output,Device device,native::LinkStats& stats,std::string& error) {
    return native::link_executable(fixture.objects,output.string(),error,&stats,native::Target::AArch64Linux,false,false,device);
}
const native::DeviceRelocationBatch& report(const native::LinkStats& stats,const char* name) {
    for(const auto& row:stats.device_batches) if(row.section==name) return row;
    std::abort();
}
void numeric_result(const std::vector<uint8_t>& image) {
    const auto text=segment(image,1),data=segment(image,2);
    require(memory_word(image,data,0,8)==0x401234);
    require(memory_word(image,data,16,8)==UINT64_C(0x1122334455667788));
    require(memory_word(image,data,8,4)==static_cast<uint32_t>(int64_t(0x401234)-4-int64_t(data.address+8)));
    require(memory_word(image,data,12,4)==0xaaaaaaaa);
    const auto entry=word(image,24,8);
    require(entry>=text.address && memory_word(image,text,entry-text.address,4)==0x14000001);
    require(memory_word(image,text,entry-text.address+4,4)==0xd65f03c0);
}
}

int main() {
    Arena arena;
    {
        Fixture fixture; native::LinkStats stats; std::string error; const auto output=arena.directory/"automatic.elf";
        require(run(fixture,output,Device::automatic,stats,error)); numeric_result(bytes(output));
        require(stats.device_relocation_cpu+stats.device_relocation_gpu==4);
        require(report(stats,".data").architecture=="aarch64" && report(stats,".data").eligible && report(stats,".data").completed);
        require(report(stats,".text").eligible && report(stats,".text").attempted && report(stats,".text").completed);
        require(stats.device_symbol_batch.architecture=="aarch64" && stats.device_symbol_batch.eligible &&
            stats.device_symbol_batch.attempted && stats.device_symbol_batch.completed);
        require(stats.device_symbol_batch.names==2 && stats.device_symbol_candidates==5 && stats.device_symbol_cpu+stats.device_symbol_gpu==2);
#ifndef CXC_GPU_CUDA
        require(stats.device_relocation_cpu==4 && stats.device_relocation_gpu==0);
        require(stats.device_symbol_cpu==2 && stats.device_symbol_gpu==0 && stats.device_symbol_batch.fallback);
#endif
    }
    {
        Fixture fixture; native::LinkStats stats; std::string error; const auto output=arena.directory/"original-cpu.elf";
        require(run(fixture,output,Device::cpu,stats,error)); numeric_result(bytes(output));
        require(stats.device_batches.empty() && stats.device_relocation_cpu==0 && stats.device_relocation_gpu==0);
    }
    {
        // Same AArch64 ELF reader path as normal driver object inputs.
        Fixture fixture; std::vector<ObjectFile> loaded; std::string error;
        for(std::size_t i=0;i<fixture.objects.size();++i) {
            const auto input=arena.directory/("aarch64-"+std::to_string(i)+".o");
            require(write_elf_object(fixture.objects[i],input.string(),error));
            require(aarch64::read_input(input.string(),loaded,error));
        }
        fixture.objects=std::move(loaded); native::LinkStats stats; const auto output=arena.directory/"loaded.elf";
        require(run(fixture,output,Device::automatic,stats,error)); numeric_result(bytes(output));
        require(report(stats,".data").architecture=="aarch64" && report(stats,".data").attempted);
    }
    {
        Fixture fixture; fixture.objects[0].sections[fixture.data].relocations.clear();
        native::LinkStats stats; std::string error; const auto output=arena.directory/"branch-only.elf";
#ifdef CXC_GPU_CUDA
        require(run(fixture,output,Device::gpu,stats,error));
#else
        require(run(fixture,output,Device::automatic,stats,error));
#endif
        const auto image=bytes(output); const auto text=segment(image,1); const auto entry=word(image,24,8);
        require(memory_word(image,text,entry-text.address,4)==0x14000001);
        require(report(stats,".text").attempted && report(stats,".text").completed);
#ifdef CXC_GPU_CUDA
        require(stats.device_relocation_gpu==1 && report(stats,".text").used==Device::gpu);
#else
        require(stats.device_relocation_cpu==1 && report(stats,".text").fallback);
#endif
    }
    {
        Fixture fixture; auto& data=fixture.objects[0].sections[fixture.data];
        data.relocations={{0,aarch64::Abs64,fixture.target,0},{4,aarch64::Prel32,fixture.target,0}};
        native::LinkStats stats; std::string error; const auto output=arena.directory/"ordered-overlap.elf";
        require(run(fixture,output,Device::automatic,stats,error));
        const auto image=bytes(output); const auto section=segment(image,2);
        require(memory_word(image,section,0,4)==0x401234);
        require(memory_word(image,section,4,4)==static_cast<uint32_t>(int64_t(0x401234)-int64_t(section.address+4)));
        require(!report(stats,".data").attempted && report(stats,".data").reason.find("overlapping")!=std::string::npos);
    }
    {
        Fixture fixture; fixture.objects[0].sections[fixture.data].relocations[1]={0,aarch64::Abs64,0,-1};
        native::LinkStats stats; std::string error; const auto output=arena.directory/"modular-wrap.elf";
        require(run(fixture,output,Device::automatic,stats,error));
        const auto image=bytes(output); require(memory_word(image,segment(image,2),0,8)==UINT64_MAX);
        require(report(stats,".data").reason.find("modular wrap")!=std::string::npos && !report(stats,".data").attempted);
    }
    {
        Fixture fixture; fixture.objects[1].symbols[1].value=UINT64_C(0x100000000);
        native::LinkStats stats; std::string error;
        require(!run(fixture,arena.directory/"prel32-range.elf",Device::automatic,stats,error));
        require(error.find("misaligned or out-of-range AArch64 relocation 261")!=std::string::npos);
        require(!report(stats,".data").attempted && report(stats,".data").fallback && !report(stats,".data").completed);
    }
    {
        Fixture fixture; fixture.objects[0].sections[fixture.data].relocations[0].offset=20;
        native::LinkStats stats; std::string error;
        require(!run(fixture,arena.directory/"bounds.elf",Device::automatic,stats,error));
        require(error.find("AArch64 relocation exceeds its section")!=std::string::npos);
    }
    {
        Fixture fixture; fixture.objects[1].architecture=target_model::Architecture::X86_64;
        native::LinkStats stats; std::string error;
        require(!run(fixture,arena.directory/"wrong-object-isa.elf",Device::automatic,stats,error));
        require(error=="aarch64-definition.o: object architecture differs from link target" && stats.device_batches.empty());
    }
    {
        Fixture fixture; fixture.objects[1].symbols[1].binding=Binding::Weak;
        native::LinkStats stats; std::string error; const auto output=arena.directory/"first-weak.elf";
        require(run(fixture,output,Device::automatic,stats,error));
        const auto image=bytes(output); require(memory_word(image,segment(image,2),0,8)==0x600000);
        require(stats.device_symbol_batch.architecture=="aarch64" && stats.device_symbol_batch.completed);
    }
    {
        Fixture fixture; auto& first=fixture.objects[0].symbols[fixture.target];
        first.section=kCommonSection; first.value=16; first.size=8;
        auto& second=fixture.objects[1].symbols[1]; second.section=kCommonSection; second.value=128; second.size=64;
        native::LinkStats stats; std::string error; const auto output=arena.directory/"merged-common.elf";
        require(run(fixture,output,Device::automatic,stats,error));
        const auto image=bytes(output); const auto data=segment(image,2); const auto selected=memory_word(image,data,0,8);
        require(selected%128==0 && selected>=data.address+data.file_size && selected+64<=data.address+data.memory_size);
        require(stats.device_symbol_batch.eligible && stats.device_symbol_batch.completed && stats.device_symbol_cpu+stats.device_symbol_gpu==2);
    }
    {
        Fixture fixture; auto& ignored=fixture.objects[0].symbols[fixture.target];
        ignored.section=kCommonSection; ignored.value=3; ignored.size=16;
        native::LinkStats stats; std::string error; const auto output=arena.directory/"original-symbol-shape.elf";
        require(run(fixture,output,Device::automatic,stats,error)); numeric_result(bytes(output));
        require(!stats.device_symbol_batch.eligible && !stats.device_symbol_batch.attempted && stats.device_symbol_batch.fallback);
        require(stats.device_symbol_batch.reason.find("common alignment")!=std::string::npos);
    }
    {
        Fixture fixture; fixture.objects.pop_back();
        fixture.objects[0].symbols[fixture.target].section=kUndefinedSection;
        fixture.objects[0].symbols[fixture.target].value=0;
        fixture.objects[0].sections[fixture.data].relocations.resize(2);
        native::LinkStats stats; std::string error; const auto output=arena.directory/"weak-zero.elf";
        require(run(fixture,output,Device::automatic,stats,error));
        const auto image=bytes(output); require(memory_word(image,segment(image,2),0,8)==0);
        require(stats.device_symbol_batch.completed && stats.device_symbol_candidates==3);
    }
    {
        Fixture fixture; symbol(fixture.objects[0],"unused-extern",Binding::Global,kUndefinedSection,0);
        native::LinkStats stats; std::string error;
        require(run(fixture,arena.directory/"unused-extern.elf",Device::automatic,stats,error));
        require(stats.device_symbol_batch.names==3 && stats.device_symbol_batch.completed);
    }
    {
        Fixture fixture; fixture.objects.pop_back(); auto& imported=fixture.objects[0].symbols[fixture.target];
        imported.binding=Binding::Global; imported.section=kUndefinedSection; imported.value=0;
        native::LinkStats stats; std::string error;
        require(!run(fixture,arena.directory/"strong-undefined.elf",Device::automatic,stats,error));
        require(error.find("undefined symbol: target")!=std::string::npos && error.find("aarch64-input.o")!=std::string::npos);
        require(stats.device_symbol_batch.completed && stats.device_batches.empty());
    }
    {
        Fixture fixture; auto& file=fixture.objects[0];
        const auto got=symbol(file,"_GLOBAL_OFFSET_TABLE_",Binding::Global,kUndefinedSection,0);
        file.sections[fixture.data].bytes.resize(32,0xaa); file.sections[fixture.data].size=32;
        file.sections[fixture.data].relocations.push_back({24,aarch64::Abs64,got,0});
        native::LinkStats stats; std::string error; const auto output=arena.directory/"linker-defined-symbol.elf";
        require(run(fixture,output,Device::automatic,stats,error));
        const auto image=bytes(output); const auto data=segment(image,2);
        require(memory_word(image,data,24,8)==data.address+32 && stats.device_symbol_batch.names==3);
    }
    {
        Fixture fixture; auto& file=fixture.objects[0];
        const auto tls=symbol(file,"tls-value",Binding::Global,kUndefinedSection,0);
        file.symbols[tls].type=SymbolType::Tls;
        native::LinkStats stats; std::string error;
        require(!run(fixture,arena.directory/"unsupported-tls.elf",Device::gpu,stats,error));
        require(error=="aarch64-input.o: AArch64 thread-local storage requires a hosted linker and runtime");
        require(!stats.device_symbol_batch.eligible && !stats.device_symbol_batch.attempted && stats.device_symbol_batch.fallback);
        require(stats.device_symbol_batch.architecture=="aarch64" && stats.device_batches.empty());
    }
    {
        Fixture fixture;
        symbol(fixture.objects[0],"early-conflict",Binding::Global,kAbsoluteSection,1);
        symbol(fixture.objects[1],"early-conflict",Binding::Global,kAbsoluteSection,2);
        fixture.objects.emplace_back(); auto& later=fixture.objects.back(); later.path="aarch64-later.o";
        later.architecture=target_model::Architecture::AArch64;
        symbol(later,"target",Binding::Global,kAbsoluteSection,3);
        native::LinkStats stats; std::string error;
        require(!run(fixture,arena.directory/"first-conflict.elf",Device::automatic,stats,error));
        require(error=="duplicate symbol: early-conflict (defined in aarch64-input.o and aarch64-definition.o)");
        require(stats.device_symbol_batch.completed && stats.device_batches.empty());
    }
    {
        Fixture fixture; fixture.objects[1].symbols[1].value=UINT64_C(0x10000000000)+0x1234;
        fixture.objects[0].sections[fixture.data].relocations={{0,aarch64::Prel64,fixture.target,0},{8,aarch64::Abs64,fixture.other,0}};
        native::LinkStats stats; std::string error; const auto output=arena.directory/"prel64-positive.elf";
#ifdef CXC_GPU_CUDA
        require(run(fixture,output,Device::gpu,stats,error));
        require(stats.device_relocation_pc64_gpu==1 && stats.device_relocation_pc64_cpu==0);
#else
        require(run(fixture,output,Device::automatic,stats,error));
#endif
        const auto image=bytes(output); const auto data=segment(image,2);
        require(memory_word(image,data,0,8)==UINT64_C(0x10000000000)+0x1234-data.address);
        require(memory_word(image,data,8,8)==UINT64_C(0x1122334455667788));
        require(report(stats,".data").pc_relative64==1 && report(stats,".data").completed);
        require(stats.device_relocation_pc64_cpu+stats.device_relocation_pc64_gpu==1);
    }
    {
        Fixture fixture; fixture.objects[1].symbols[1].value=16;
        fixture.objects[0].sections[fixture.data].relocations={{0,aarch64::Prel64,fixture.target,0},{8,aarch64::Abs64,fixture.other,0}};
        native::LinkStats stats; std::string error; const auto output=arena.directory/"prel64-negative.elf";
        require(run(fixture,output,Device::automatic,stats,error));
        const auto image=bytes(output); const auto data=segment(image,2);
        require(memory_word(image,data,0,8)==UINT64_C(16)-data.address);
        require(stats.device_relocation_pc64_cpu+stats.device_relocation_pc64_gpu==1);
    }
#ifndef CXC_GPU_CUDA
    {
        Fixture fixture; native::LinkStats stats; std::string error;
        require(!run(fixture,arena.directory/"gpu-required.elf",Device::gpu,stats,error));
        require(error.find("GPU symbol stage:")!=std::string::npos);
        require(stats.device_symbol_batch.architecture=="aarch64" && stats.device_symbol_batch.attempted &&
            !stats.device_symbol_batch.completed && stats.device_batches.empty());
    }
#else
    {
        Fixture fixture; native::LinkStats stats; std::string error; const auto output=arena.directory/"actual-gpu.elf";
        require(run(fixture,output,Device::gpu,stats,error)); numeric_result(bytes(output));
        require(stats.device_relocation_gpu==4 && stats.device_relocation_cpu==0 && report(stats,".data").used==Device::gpu);
        require(stats.device_symbol_gpu==2 && stats.device_symbol_cpu==0 && !stats.device_symbol_batch.fallback);
    }
#endif
}

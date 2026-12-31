// SPDX-License-Identifier: Apache-2.0
// Each negative changes a real decoded input, its final on-disk image, or
// both. No edited binary is executed. Only the in-memory copies are mutated.
#include "native_strict_heap_sync.h"
#include "native/object/elf_object.h"
#include <cstdio>
#include <cstring>

namespace {
using namespace native::object;
using namespace native::link;
bool decimal(const char* p,uint64_t& out) {
    if(!*p)return false;
    out=0;
    for(;*p;++p) {
        if(*p<'0'||*p>'9'||out>=uint64_t(1)<<56)return false;
        out=10*out+unsigned(*p-'0');
    }
    return out!=0;
}
bool equal_name(const char* a,const char* b) {return std::strcmp(a,b)==0;}
bool measured(const ObjectFile& o,const Symbol& s,unsigned member) {
    if(!s.section||s.section>=o.sections.size()||s.type!=SymbolType::Function)return false;
    auto name=o.string(s.name);
    // Independent inventory of included functions in these exact real
    // sources. Production does not depend on a local mangled name.
    if(member==0)return !equal_name(name,"calloc")&&!equal_name(name,"realloc");
    if(member==1)return true;
    return s.binding==Binding::Local||equal_name(name,"cxcrt_allocate")||equal_name(name,"cxcrt_deallocate");
}

struct Run {
    ObjectFile heap,sync,host;
    std::vector<uint8_t> image;
    HeapSyncPlacements p;
    uint64_t text_bias=0;
    unsigned bodies=0,bytes=0,fixups=0,refused=0;
    HeapSyncCheck check() const {return check_native_heap_sync(heap,sync,host,image,p);}
    bool reject(const char* kind,uint64_t i) {
        if(!check().covered()){++refused;return true;}
        std::printf("accepted changed %s at %llu\n",kind,(unsigned long long)i);return false;
    }
    bool sweep(ObjectFile& o,uint64_t address,unsigned member) {
        if(address<text_bias)return false;
        for(auto& s:o.symbols) {
            if(!measured(o,s,member))continue;
            auto& sec=o.sections[s.section];
            ++bodies;
            for(uint64_t i=s.value;i<s.value+s.size;++i) {
                const uint64_t offset=address-text_bias+i;
                if(offset>=image.size()||i>=sec.bytes.size())return false;
                auto& input=sec.bytes[i];
                auto& output=image[offset];
                input^=1;
                if(!reject("input",i))return false;
                output^=1;
                if(!reject("matched input and image",i))return false;
                input^=1;
                if(!reject("image",i))return false;
                output^=1;
                ++bytes;
            }
            for(auto& f:sec.relocations) {
                if(f.offset<s.value||f.offset>=s.value+s.size)continue;
                auto prior=f;
                ++f.addend;if(!reject("addend",f.offset))return false;f=prior;
                f.symbol=0;if(!reject("owner",f.offset))return false;f=prior;
                ++f.offset;if(!reject("field",f.offset))return false;f=prior;
                f.type=f.type==R_X86_64_PC32?R_X86_64_PLT32:R_X86_64_PC32;
                if(!reject("role",f.offset))return false;
                f=prior;++fixups;
            }
            auto old=s.binding;
            s.binding=Binding::Weak;
            if(!reject("weak",s.value))return false;
            s.binding=old;
            --s.size;
            if(!reject("short",s.value))return false;
            ++s.size;
        }
        return check().covered();
    }
    bool placement(uint64_t& address) {
        uint64_t old=address;
        address+=16;
        if(!reject("placement",old))return false;
        address=UINT64_MAX;
        if(!reject("placement overflow",old))return false;
        address=old;return true;
    }
};
}

int main(int argc,char** argv) {
    if(argc!=11)return 1;
    Run run;
    auto& p=run.p;
    if(!decimal(argv[5],p.heap)||!decimal(argv[6],p.sync)||!decimal(argv[7],p.host)||
       !decimal(argv[8],p.buckets)||!decimal(argv[9],p.sizes)||!decimal(argv[10],run.text_bias))return 2;
    std::string err;
    if(!read_elf_object(argv[1],run.heap,err)||!read_elf_object(argv[2],run.sync,err)||
       !read_elf_object(argv[3],run.host,err)||!read_object_bytes(argv[4],run.image,err)){
        std::printf("input error %s\n",err.c_str());return 3;
    }
    auto q=run.check();
    if(!q.covered()){std::printf("rejected %s\n",q.failure);return 4;}
    if(q.lock_calls!=2||q.unlock_calls!=3||q.bucket_references!=2||q.bodies!=21||
       q.local_syscalls!=2||q.branches!=58||q.direct_calls!=29) {
        std::printf("unexpected branch or call count %u %u\n",q.branches,q.direct_calls);
        return 5;
    }
    if(!run.sweep(run.heap,p.heap,0)||!run.sweep(run.sync,p.sync,1)||
       !run.sweep(run.host,p.host,2)||run.bodies!=q.bodies||run.bytes!=q.bytes||
       run.fixups!=q.direct_calls+5)return 6;
    if(!run.placement(p.heap)||!run.placement(p.sync)||!run.placement(p.host)||
       !run.placement(p.sizes)||!run.placement(p.buckets))return 7;
    if(check_native_heap_sync(run.heap,run.host,run.sync,run.image,p).covered())return 8;
    for(auto& sec:run.heap.sections)if(sec.kind==SectionKind::Bss) {
        sec.kind=SectionKind::Data;
        if(!run.reject("nonzero storage",p.buckets))return 9;
        sec.kind=SectionKind::Bss;
    }
    for(auto& s:run.heap.symbols)if(s.size==128&&s.type==SymbolType::Object&&s.section) {
        auto& table=run.heap.sections[s.section].bytes;
        if(s.value+128>table.size())return 10;
        for(unsigned i=0;i<128;++i) {
            table[s.value+i]^=1;
            if(!run.reject("size table",i))return 11;
            table[s.value+i]^=1;
        }
    }
    if(!run.check().covered())return 12;
    std::printf("G1_HEAP_SYNC bodies=%u bytes=%u branches=%u calls=%u lock=%u unlock=%u "
                "kernel=%u fixups=%u negative=%u\n",
                q.bodies,q.bytes,q.branches,q.direct_calls,q.lock_calls,q.unlock_calls,
                q.local_syscalls,run.fixups,run.refused+1);
    return 42;
}

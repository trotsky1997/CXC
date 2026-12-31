// SPDX-License-Identifier: Apache-2.0
#include "native/link/elf_shared.h"
#include "native/image/executable_file.h"
#include "native/object/elf_format.h"
#include "support/content_sha256.h"
#include <algorithm>
#include <cstring>
#include <fstream>

namespace native::link {
namespace {
using Bytes=std::vector<uint8_t>;
using object::put16;
using object::put32;
using object::put64;
constexpr uint64_t max_library=64ULL<<20;
constexpr uint64_t max_input=256ULL<<20;
constexpr uint32_t max_exports=262144;
constexpr uint32_t max_imports=16384;
constexpr uint32_t max_name=4096;
constexpr uint64_t page=4096;
constexpr uint64_t stub_size=8;

bool contained(uint64_t at,uint64_t count,uint64_t total) {
    return at<=total && count<=total-at;
}
uint64_t word(const Bytes& b,uint64_t at,unsigned width) {
    uint64_t value=0;
    for(unsigned n=0;n<width;++n)value|=uint64_t(b[at+n])<<(8*n);
    return value;
}
void patch(Bytes& b,uint64_t at,uint64_t value,unsigned width) {
    for(unsigned n=0;n<width;++n)b[at+n]=static_cast<uint8_t>(value>>(n*8));
}
void pad(Bytes& b,uint64_t alignment) {
    b.resize((b.size()+alignment-1)&~(alignment-1),0);
}
std::string digest(const Bytes& bytes) {
    uint8_t hash[32];
    cxc::content_identity::sha256_bytes(bytes.data(),bytes.size(),hash);
    std::string text;
    for(auto b:hash) {
        text.push_back("0123456789abcdef"[b>>4]);
        text.push_back("0123456789abcdef"[b&15]);
    }
    return text;
}
struct Section {
    uint64_t offset=0,bytes=0,entry=0;
    uint32_t kind=0,link=0,count=0;
};
bool read_name(const Bytes& b,const Section& strings,uint64_t index,std::string& result) {
    if(index>=strings.bytes)return false;
    const auto start=strings.offset+index;
    uint64_t end=start;
    while(end<strings.offset+strings.bytes && end-start<=max_name && b[end])++end;
    if(end==start || end-start>max_name || end>=strings.offset+strings.bytes)return false;
    result=std::string(reinterpret_cast<const char*>(b.data()+start),end-start);
    return true;
}
bool absolute_path(const std::string& path) {
    if(path.size()<2||path.front()!='/'||path.size()>=max_name)return false;
    for(char c:path)if(c=='\0'||c=='\r'||c=='\n'||c==':'||c=='$'||c==';')return false;
    return true;
}
bool simple_soname(const std::string& name) {
    if(name.empty()||name.size()>255||name[0]=='.')return false;
    for(unsigned char ch:name)if(!((ch>='a'&&ch<='z')||(ch>='A'&&ch<='Z')||
        (ch>='0'&&ch<='9')||ch=='_'||ch=='+'||ch=='.'||ch=='-'))return false;
    return true;
}
uint32_t elf_hash(const std::string& name) {
    uint32_t hash=0;
    for(unsigned char c:name) {
        hash=(hash<<4)+c;
        const uint32_t high=hash&0xf0000000u;
        hash^=high>>24;
        hash&=~high;
    }
    return hash;
}
}

bool ElfSharedImage::read(const SharedInputs& inputs,std::string& error) {
    if(inputs.libraries.empty()||inputs.libraries.size()>32||
       (!inputs.runtime_path.empty()&&!absolute_path(inputs.runtime_path))) {
        error="shared linking requires 1 to 32 libraries and an optional absolute runtime path";
        return false;
    }
    report_.runtime_path=inputs.runtime_path;
    uint64_t remaining=max_input;
    for(const auto& path:inputs.libraries) {
        if(!read_provider(path,remaining,error))return false;
        remaining-=report_.providers.back().bytes;
    }
    return true;
}

bool ElfSharedImage::read_provider(const std::string& path,uint64_t budget,std::string& error) {
    const auto fail=[&](const std::string& message){error=path+": "+message;return false;};
    if(!absolute_path(path))return fail("expected an explicit absolute shared library input");
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    const auto end=in.tellg();
    if(!in||end<64||uint64_t(end)>max_library||uint64_t(end)>budget)
        return fail("cannot read bounded ELF shared library");
    Bytes b(static_cast<size_t>(end));
    in.seekg(0);
    in.read(reinterpret_cast<char*>(b.data()),b.size());
    if(!in||word(b,0,4)!=0x464c457f||b[4]!=2||b[5]!=1||b[6]!=1||(b[7]!=0&&b[7]!=3)||
       word(b,16,2)!=3||word(b,18,2)!=object::kEmX86_64||word(b,20,4)!=1||
       word(b,52,2)!=64||word(b,54,2)!=56||word(b,58,2)!=64)
        return fail("expected a little-endian x86-64 ELF64 shared library");
    const uint64_t phoff=word(b,32,8),pcount=word(b,56,2);
    const uint64_t shoff=word(b,40,8),count=word(b,60,2);
    if(!pcount||pcount>1024||!contained(phoff,pcount*56,b.size())||
       !count||count>8192||!contained(shoff,count*64,b.size()))
        return fail("invalid shared program or section table");
    uint64_t dynamic_offset=0,dynamic_bytes=0;
    std::vector<std::pair<uint64_t,uint64_t>> executable;
    for(uint64_t i=0;i<pcount;++i) {
        const uint64_t p=phoff+56*i,kind=word(b,p,4);
        if(kind!=1&&kind!=2)continue;
        const auto at=word(b,p+8,8),size=word(b,p+32,8),vaddr=word(b,p+16,8);
        if(!contained(at,size,b.size())||size>word(b,p+40,8))return fail("invalid shared segment extent");
        if(kind==2) {
            if(dynamic_bytes||!size)return fail("unexpected shared dynamic segment");
            dynamic_offset=at;dynamic_bytes=size;
        } else if(word(b,p+4,4)&1)executable.emplace_back(vaddr,size);
    }
    if(!dynamic_bytes||executable.empty())return fail("missing executable or dynamic shared segment");
    std::vector<Section> sections;
    unsigned symbols=0,dynamic=0,versions=0,definitions=0;
    for(unsigned i=0;i<count;++i) {
        const uint64_t s=shoff+i*64;
        Section sec;
        sec.kind=uint32_t(word(b,s+4,4));sec.offset=word(b,s+24,8);sec.bytes=word(b,s+32,8);
        sec.entry=word(b,s+56,8);sec.link=uint32_t(word(b,s+40,4));sec.count=uint32_t(word(b,s+44,4));
        if(sec.kind!=8&&!contained(sec.offset,sec.bytes,b.size()))return fail("invalid shared section extent");
        sections.push_back(sec);
        unsigned* slot=sec.kind==11?&symbols:sec.kind==6?&dynamic:
            sec.kind==0x6fffffff?&versions:sec.kind==0x6ffffffd?&definitions:nullptr;
        if(slot) {
            if(*slot||!i)return fail("ambiguous shared dynamic table");
            *slot=i;
        }
    }
    if(!symbols||!dynamic)return fail("missing shared symbol or dynamic table");
    const auto& sym=sections[symbols];
    const auto& dyn=sections[dynamic];
    if(sym.entry!=24||!sym.bytes||sym.bytes%24||sym.bytes/24>max_exports||
       dyn.offset!=dynamic_offset||dyn.bytes!=dynamic_bytes||dyn.entry!=16||dyn.bytes%16||
       sym.link>=count||dyn.link!=sym.link||sections[sym.link].kind!=3)
        return fail("inconsistent shared symbol table");
    const auto& strings=sections[sym.link];
    SharedProvider provider;
    provider.path=path;provider.bytes=b.size();provider.sha256=digest(b);
    bool terminated=false;
    for(uint64_t offset=dyn.offset;offset<dyn.offset+dyn.bytes;offset+=16) {
        const auto tag=word(b,offset,8),value=word(b,offset+8,8);
        if(!tag){terminated=true;break;}
        if(tag==14&&(!provider.soname.empty()||!read_name(b,strings,value,provider.soname)))
            return fail("invalid shared library SONAME");
        if(tag==0x6ffffffb&&(value&0x08000000))return fail("a PIE is not a shared library provider");
    }
    if(!terminated||!simple_soname(provider.soname))return fail("expected one bounded library SONAME");
    for(const auto& other:report_.providers)
        if(provider.soname==other.soname)return fail("duplicate shared library SONAME");
    const auto& vs=sections[versions];
    if(versions&&(vs.link!=symbols||vs.entry!=2||vs.bytes!=2*(sym.bytes/24)))
        return fail("invalid shared symbol version table");
    std::map<uint32_t,std::string> version_names;
    if(definitions) {
        const auto& vd=sections[definitions];
        if(!versions||vd.link!=sym.link||!vd.count||vd.count>32767)return fail("invalid shared version definition table");
        uint64_t at=0;
        for(uint32_t i=0;i<vd.count;++i) {
            const uint64_t row=vd.offset+at;
            if(!contained(at,20,vd.bytes)||word(b,row,2)!=1)return fail("invalid shared version definition");
            const auto id=uint32_t(word(b,row+4,2));
            const uint64_t aux=word(b,row+12,4),next=word(b,row+16,4);
            std::string name;
            if(!id||id>32767||aux<20||!contained(at+aux,8,vd.bytes)||
               !read_name(b,strings,word(b,row+aux,4),name)||word(b,row+8,4)!=elf_hash(name)||
               !version_names.emplace(id,name).second)
                return fail("invalid shared version name");
            if(i+1==vd.count ? next!=0 : next<20||next>vd.bytes-at)
                return fail("invalid shared version chain");
            at+=next;
        }
    }
    for(uint64_t i=1;i<sym.bytes/24;++i) {
        const auto s=sym.offset+i*24;
        const unsigned binding=b[s+4]>>4,type=b[s+4]&15,visibility=b[s+5]&3;
        const uint64_t section=word(b,s+6,2);
        if(!section||(binding!=1&&binding!=2)||(type!=2&&type!=10)||(visibility!=0&&visibility!=3))continue;
        const uint32_t index=versions?uint32_t(word(b,vs.offset+2*i,2)):1u;
        if(!index||(index&0x8000u))continue;
        const uint64_t value=word(b,s+8,8),size=word(b,s+16,8);
        bool placed=false;
        for(const auto& range:executable)
            if(value>=range.first&&contained(value-range.first,size?size:1,range.second)){placed=true;break;}
        if(section>=count||!placed)return fail("shared function outside executable load");
        std::string name,version;
        if(!read_name(b,strings,word(b,s,4),name))return fail("invalid shared function name");
        if(index>1) {
            const auto entry=version_names.find(index);
            if(entry==version_names.end())return fail("missing default function version");
            version=entry->second;
        }
        if(definitions_.size()>=max_exports)return fail("combined shared symbol budget exceeded");
        definitions_.emplace(name,Definition{uint32_t(report_.providers.size()),version});
        ++provider.exports;
    }
    if(!provider.exports)return fail("no eligible shared functions");
    report_.providers.push_back(std::move(provider));
    return true;
}

bool ElfSharedImage::bind(const std::string& name,uint64_t& index) {
    const auto found=definitions_.find(name);
    if(found==definitions_.end())return false;
    index=report_.functions.size();
    report_.functions.push_back({name,found->second.version,found->second.provider});
    return true;
}

bool ElfSharedImage::place(Bytes& code,Bytes& data,uint64_t limit,std::string& error) {
    const auto count=report_.functions.size();
    if(!count||count>max_imports) {
        error="shared function import count outside selected profile";
        return false;
    }
    // All absolute fields initially hold offsets in the data segment.
    // Record each site once and resolve it after the normal static layout.
    const auto address=[&](uint64_t value){pointers_.push_back(data.size());put64(data,value);};
    Bytes strings(1,0);
    std::map<std::string,uint32_t> offsets;
    const auto intern=[&](const std::string& name) {
        auto [at,inserted]=offsets.emplace(name,uint32_t(strings.size()));
        if(inserted) {
            strings.insert(strings.end(),name.begin(),name.end());
            strings.push_back(0);
        }
        return at->second;
    };
    for(const auto& lib:report_.providers)intern(lib.soname);
    if(!report_.runtime_path.empty())intern(report_.runtime_path);
    pad(code,16);
    stubs_=code.size();
    code.resize(stubs_+count*stub_size,0x90);
    // Keep all loader-written slots and the metadata on dedicated pages.
    // No application global shares the read-only-after-relocation area.
    pad(data,page);
    protected_start_=got_=data.size();
    data.resize(data.size()+count*8,0);
    const auto symbols=data.size();
    data.resize(symbols+24,0);
    std::vector<std::map<std::string,uint16_t>> by_provider(report_.providers.size());
    uint32_t next_version=2;
    for(const auto& fn:report_.functions) {
        put32(data,intern(fn.name));put32(data,0x12); // STB_GLOBAL, STT_FUNC, SHN_UNDEF
        put64(data,0);put64(data,0);
        if(!fn.version.empty()) {
            intern(fn.version);
            if(by_provider[fn.provider].emplace(fn.version,uint16_t(next_version)).second)++next_version;
        }
    }
    const auto hash=data.size();
    // SysV hash. There are no definitions in this executable's dynamic
    // symbol table. Its single bucket is empty, nchain includes STN_UNDEF.
    put32(data,1);put32(data,count+1);
    data.resize(data.size()+4*(count+2),0);
    const auto versions=data.size();
    put16(data,0);
    for(const auto& fn:report_.functions)
        put16(data,fn.version.empty()?1:by_provider[fn.provider].at(fn.version));
    pad(data,8);
    const auto needs=data.size();
    uint32_t groups=0;
    for(const auto& table:by_provider)if(!table.empty())++groups;
    uint32_t group=0;
    for(uint32_t n=0;n<by_provider.size();++n) {
        const auto& table=by_provider[n];
        if(table.empty())continue;
        put16(data,1);put16(data,table.size());put32(data,intern(report_.providers[n].soname));
        put32(data,16);put32(data,++group<groups?16+16*table.size():0);
        uint32_t row=0;
        for(const auto& pair:table) {
            put32(data,elf_hash(pair.first));put16(data,0);put16(data,pair.second);
            put32(data,intern(pair.first));put32(data,++row<table.size()?16:0);
        }
    }
    const auto names=data.size();
    data.insert(data.end(),strings.begin(),strings.end());
    pad(data,8);
    const auto relas=data.size();
    for(uint64_t i=0;i<count;++i) {
        address(got_+8*i);
        put64(data,((i+1)<<32)|6); // R_X86_64_GLOB_DAT, resolved before entry
        put64(data,0);
    }
    dynamic_=data.size();
    const auto val=[&](uint64_t tag,uint64_t v){put64(data,tag);put64(data,v);};
    const auto ptr=[&](uint64_t tag,uint64_t v){put64(data,tag);address(v);};
    for(const auto& lib:report_.providers)val(1,offsets.at(lib.soname));
    // DT_RPATH is explicit and transitive for the selected library closure.
    if(!report_.runtime_path.empty())val(15,offsets.at(report_.runtime_path));
    ptr(4,hash);ptr(5,names);val(10,strings.size());ptr(6,symbols);val(11,24);
    ptr(7,relas);val(8,24*count);val(9,24);
    if(groups) {
        ptr(0x6ffffff0,versions);
        ptr(0x6ffffffe,needs);
        val(0x6fffffff,groups);
    }
    val(30,8); // DT_FLAGS = DF_BIND_NOW
    val(0,0);
    dynamic_size_=data.size()-dynamic_;
    pad(data,page);
    end_=data.size();
    if(code.size()>limit||data.size()>limit) {
        error="shared library metadata exceeds native link size limit";
        return false;
    }
    return true;
}

bool ElfSharedImage::resolve(ExecutableLayout& layout,Bytes& code,Bytes& data,std::string& error) {
    layout.dynamic_offset=layout.data_offset+dynamic_;
    layout.dynamic_bytes=dynamic_size_;
    layout.relro_offset=layout.data_offset+protected_start_;
    layout.relro_bytes=end_-protected_start_;
    for(uint64_t at:pointers_)
        patch(data,at,layout.data_address+word(data,at,8),8);
    for(uint64_t n=0;n<report_.functions.size();++n) {
        const auto at=stub(n);
        const auto slot=layout.data_address+got_+8*n;
        const auto pc=layout.text_address+at+6;
        if(slot<pc||slot-pc>0x7fffffff) {
            error="shared function slot outside signed PC-relative range";
            return false;
        }
        code[at]=0xff;code[at+1]=0x25;
        patch(code,at+2,slot-pc,4); // jmp *slot(%rip), preserving the call ABI
    }
    return true;
}

bool ElfSharedImage::verify(const std::string& path,const ExecutableLayout& layout,const Bytes& code,
                            const Bytes& data,std::string& error) {
    std::ifstream in(path,std::ios::binary);
    const auto matches=[&](uint64_t at,const Bytes& expected,uint64_t start,uint64_t size) {
        if(!contained(start,size,expected.size()))return false;
        in.seekg(at);
        uint8_t buffer[4096];
        while(size) {
            const uint64_t step=std::min<uint64_t>(size,sizeof(buffer));
            in.read(reinterpret_cast<char*>(buffer),step);
            if(!in||std::memcmp(buffer,expected.data()+start,step)!=0)return false;
            size-=step;start+=step;
        }
        return true;
    };
    if(!in||!matches(layout.text_offset+stubs_,code,stubs_,report_.functions.size()*stub_size)||
       !matches(layout.relro_offset,data,protected_start_,layout.relro_bytes)) {
        error="linked ELF shared metadata or import stub readback mismatch";
        return false;
    }
    report_.readback=true;
    return true;
}

} // namespace native::link

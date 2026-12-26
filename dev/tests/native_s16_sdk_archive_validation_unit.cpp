// SPDX-License-Identifier: Apache-2.0
// Direct test using the exact archive genuinely built by the S16 installer.
// All negative mutations are private in-memory metadata, never executed.
#include "driver/native_sdk_archive_validation.h"
#include "support/archive.h"
#include <algorithm>
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string_view>
#include <vector>
namespace {
using Bytes=std::vector<uint8_t>;
uint64_t le(const Bytes& b,size_t at,unsigned width) {
    assert(at<=b.size()&&width<=b.size()-at&&width<=8);
    uint64_t x=0;for(unsigned i=0;i<width;++i)x|=uint64_t(b[at+i])<<(8*i);return x;
}
void putle(Bytes& b,size_t at,unsigned width,uint64_t x) {
    assert(at<=b.size()&&width<=b.size()-at&&width<=8);
    for(unsigned i=0;i<width;++i)b[at+i]=uint8_t(x>>(8*i));
}
void putbe32(Bytes& b,size_t at,uint32_t x) {
    assert(at+4<=b.size());
    for(unsigned i=0;i<4;++i)b[at+i]=uint8_t(x>>(24-8*i));
}
size_t find_symbol(const Bytes& b,const archive::Member& m,std::string_view wanted) {
    // Identify a real ELF64 little endian symbol within a valid produced
    // member; modify only the test copy's selected record.
    const size_t base=m.offset;
    const auto shoff=le(b,base+40,8),shstride=le(b,base+58,2),shnum=le(b,base+60,2);
    assert(shstride==64&&shoff+shstride*shnum<=m.size);
    for(size_t i=0;i<shnum;++i) {
        const auto sh=base+shoff+i*shstride;
        if(le(b,sh+4,4)!=2)continue;
        const auto off=le(b,sh+24,8),size=le(b,sh+32,8),link=le(b,sh+40,4),stride=le(b,sh+56,8);
        assert(link<shnum&&stride==24&&off+size<=m.size);
        const auto str=base+shoff+link*shstride;
        const auto so=le(b,str+24,8),ss=le(b,str+32,8);
        assert(so+ss<=m.size);
        for(size_t j=0;j<size;j+=stride) {
            const auto sym=base+off+j;
            const auto name=le(b,sym,4);assert(name<ss);
            size_t end=name;
            while(end<ss&&b[base+so+end]!=0)++end;
            assert(end<ss);
            std::string_view text(reinterpret_cast<const char*>(b.data()+base+so+name),end-name);
            if(text==wanted)return sym;
        }
    }
    assert(false&&"expected actual ELF export");
    return 0;
}
}
int main(int argc,char** argv) {
    assert(argc==2);
    std::ifstream file(argv[1],std::ios::binary);
    assert(file);
    Bytes actual(std::istreambuf_iterator<char>(file),{});
    uint64_t count=99;
    std::string error;
    assert(driver::validate_native_sdk_archive(actual,count,error)&&count==2&&error.empty());
    std::vector<archive::Member> members;
    assert(archive::members(actual,members,error)&&members.size()==2);
    unsigned rejects=0;
    auto refuse=[&](const Bytes& bytes,std::string_view require) {
        count=99;error.clear();
        assert(!driver::validate_native_sdk_archive(bytes,count,error)&&count==0);
        if(error.find(require)==std::string::npos) {
            std::cerr<<"expected "<<require<<", observed "<<error<<"\n";return false;
        }
        ++rejects;std::cout<<"archive boundary: "<<error<<'\n';return true;
    };
    Bytes short_file(actual.begin(),actual.begin()+20);
    assert(refuse(short_file,"malformed archive"));
    Bytes wrong_name=actual;
    wrong_name[members[0].offset-60]='z';
    assert(refuse(wrong_name,"member identity/order"));
    Bytes wrong_machine=actual;
    putle(wrong_machine,members[0].offset+18,2,183);
    assert(refuse(wrong_machine,"memory.obj"));
    // The actual defined public function has a precise symbol record. A
    // genuine undefined nonlocal cannot be accepted as a closed member.
    const auto memcpy_sym=find_symbol(actual,members[0],"memcpy");
    Bytes unresolved=actual;
    putle(unresolved,memcpy_sym+6,2,0);
    putle(unresolved,memcpy_sym+8,8,0);
    putle(unresolved,memcpy_sym+16,8,0);
    assert(refuse(unresolved,"unresolved nonlocal symbol memcpy"));
    // A local or weak provider is not a required strong public export.
    Bytes not_strong=actual;
    not_strong[memcpy_sym+4]=(2u<<4)|(not_strong[memcpy_sym+4]&15u);
    assert(refuse(not_strong,"unexpected or non-callable export memcpy"));
    // Actual GNU32 index starts at the ordinary index member payload. Its
    // first recorded real symbol must bind that symbol's actual member,
    // not another valid member header.
    const auto index=archive::symbol_index(actual,members);
    assert(index.supported&&index.format=="gnu32"&&!index.entries.empty());
    const auto index_entry=4+8+60;
    Bytes index_wrong=actual;
    const auto other=1-index.entries[0].member;
    putbe32(index_wrong,index_entry,static_cast<uint32_t>(members[other].offset-60));
    assert(refuse(index_wrong,"symbol index does not bind the actual member definition"));
    Bytes oversize(1024*1024+1,0);
    assert(refuse(oversize,"size is outside the bounded native-minimal profile"));
    std::cout<<"S16_NATIVE_SDK_ARCHIVE_VALIDATION_PASS valid_members=2 rejected="<<rejects<<'\n';
}

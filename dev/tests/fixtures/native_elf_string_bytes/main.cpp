// SPDX-License-Identifier: Apache-2.0
#include "native/object/elf_string_bytes.h"

using native::object::ElfStringByteWork;
using native::object::assign_elf_string_bytes;

int failure_control(){
    const std::size_t n=8*1024*1024;
    std::vector<char> source;
    source.resize(n);
    source[0]='A';source[n/2]=static_cast<char>(255);source[n-1]=static_cast<char>(128);
    const auto* source_address=source.data();const auto source_cap=source.capacity();
    std::vector<uint8_t> destination={9,8,7};
    const auto* retained=destination.data();const auto cap=destination.capacity();
    ElfStringByteWork work;
    bool refused=false;
    try {
        assign_elf_string_bytes<true>(destination,source,&work);
    } catch(const std::bad_alloc&) {refused=true;}
    catch(...) {return 9;}
    if(!refused||work.copied!=0||destination.data()!=retained||
       destination.capacity()!=cap||destination.size()!=3||
       destination[0]!=9||destination[1]!=8||destination[2]!=7)return 10;
    if(source.data()!=source_address||source.capacity()!=source_cap||source.size()!=n||
       source[0]!='A'||static_cast<unsigned char>(source[n/2])!=255||
       static_cast<unsigned char>(source[n-1])!=128)return 11;
    return 42;
}

int main(int argc,char**){
    if(argc==2)return failure_control();
    if(argc!=1)return 8;
    std::vector<char> source;
    source.reserve(256);
    for(unsigned i=0;i<256;++i)source.push_back(static_cast<char>(i));
    const auto* address=source.data();const auto cap=source.capacity();
    std::vector<uint8_t> destination={9,8,7};
    ElfStringByteWork every;
    assign_elf_string_bytes<true>(destination,source,&every);
    if(source.data()!=address||source.capacity()!=cap||source.size()!=256||
       destination.size()!=256||every.copied!=256)return 1;
    for(unsigned i=0;i<256;++i){
        if(static_cast<unsigned char>(source[i])!=i||destination[i]!=i)return 2;
    }
    const std::vector<char> small={'\0','A',static_cast<char>(255),static_cast<char>(128)};
    const auto* retained=destination.data();const auto retained_cap=destination.capacity();
    ElfStringByteWork reuse;
    assign_elf_string_bytes<true>(destination,small,&reuse);
    if(destination.data()!=retained||destination.capacity()!=retained_cap||
       destination.size()!=4||destination[0]!=0||destination[1]!=65||
       destination[2]!=255||destination[3]!=128||reuse.copied!=4)return 3;
    const std::vector<char> empty;
    ElfStringByteWork none;
    assign_elf_string_bytes<true>(destination,empty,&none);
    if(!destination.empty()||destination.data()!=retained||
       destination.capacity()!=retained_cap||none.copied!=0)return 4;
    return 42;
}

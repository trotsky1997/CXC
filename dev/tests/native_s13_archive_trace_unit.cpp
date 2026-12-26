// SPDX-License-Identifier: Apache-2.0
#include "support/archive.h"
#include <cassert>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

namespace {
using Bytes = std::vector<uint8_t>;
void append(Bytes& out, const std::string& s) {
    out.insert(out.end(), s.begin(), s.end());
}
void word(Bytes& out, uint32_t n) {
    for (int i=24; i>=0; i-=8) out.push_back(uint8_t(n >> i));
}
void field(Bytes& out,const std::string& text,size_t width) {
    assert(text.size()<=width);
    append(out,text);
    out.insert(out.end(),width-text.size(),' ');
}
void member(Bytes& out,const std::string& name,const Bytes& bytes) {
    field(out,name,16);field(out,"0",12);field(out,"0",6);field(out,"0",6);
    field(out,"100644",8);field(out,std::to_string(bytes.size()),10);
    append(out,"\x60\n");
    out.insert(out.end(),bytes.begin(),bytes.end());
    if(bytes.size()%2) out.push_back('\n');
}
Bytes genuine_envelope() {
    Bytes out;
    append(out,"!<arch>\n");
    Bytes index;
    // Actual System V 32-bit symbol table points to member headers.
    // Index bytes: count + 2 offsets + "first\0second\0" = 25, rounded to 26.
    word(index,2); word(index,94); word(index,158);
    append(index,std::string("first\0second\0",13));
    assert(index.size()==25);
    member(out,"/",index);
    assert(out.size()==94);
    member(out,"one.o/",Bytes{1,2,3});
    assert(out.size()==158);
    member(out,"two.o/",Bytes{4,5});
    return out;
}
}
int main() {
    const Bytes bytes=genuine_envelope();
    std::string error;
    std::vector<archive::Member> files;
    assert(archive::members(bytes,files,error)&&error.empty());
    assert(files.size()==2&&files[0].name=="one.o"&&files[0].offset==154&&files[0].size==3);
    assert(files[1].name=="two.o"&&files[1].offset==218&&files[1].size==2);
    auto index=archive::symbol_index(bytes,files);
    assert(index.supported&&index.offset_bits==32&&index.format=="gnu32"&&index.entries.size()==2);
    assert(index.entries[0].name=="first"&&index.entries[0].member==0);
    assert(index.entries[1].name=="second"&&index.entries[1].member==1);
    Bytes truncated(bytes.begin(),bytes.end()-1);
    std::vector<archive::Member> rejected;
    assert(!archive::members(truncated,rejected,error)&&error=="malformed archive");
    Bytes badpad=bytes;
    badpad[157]=' ';
    rejected.clear();
    assert(!archive::members(badpad,rejected,error)&&error=="malformed archive");
    Bytes shortheader(bytes.begin(),bytes.begin()+20);
    rejected.clear();
    assert(!archive::members(shortheader,rejected,error)&&error=="malformed archive");
    std::cout << "S13_ARCHIVE_TRACE_UNIT_PASS members=2 index_entries=2 rejected_envelopes=3\n";
}

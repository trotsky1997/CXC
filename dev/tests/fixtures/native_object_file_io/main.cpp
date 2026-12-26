// SPDX-License-Identifier: Apache-2.0
#include <cx/native_output.hpp>
#include "../../../src/support/byte_output.h"
#include "../../../src/support/file_bytes.h"
#include "../../../src/support/quoted_byte_runs.h"
#include <cstring>

int main() {
    namespace io=cxc::support::file_bytes;
    namespace emit=cxc::support::byte_output;
    const uint8_t raw[]={0,1,127,128,255,42};
    if(io::write("bytes.bin",raw,sizeof(raw))!=io::Status::ok)return 1;
    std::vector<uint8_t> data;
    data.push_back(9);data.push_back(8);
    if(io::read("bytes.bin",data,5)!=io::Status::size_failed||data.size()!=2||data[0]!=9||data[1]!=8)return 2;
    if(io::read("missing.bin",data)!=io::Status::open_failed||data.size()!=2||data[0]!=9)return 3;
    if(io::read("bytes.bin",data)!=io::Status::ok||data.size()!=sizeof(raw)||::memcmp(data.data(),raw,sizeof(raw)))return 4;
    if(io::write("empty.bin",nullptr,0)!=io::Status::ok||io::read("empty.bin",data)!=io::Status::ok||!data.empty())return 5;
    if(io::write("invalid.bin",nullptr,1)!=io::Status::write_failed||
       io::write("absent-dir/out",raw,1)!=io::Status::open_failed)return 6;

    const char listing_bytes[]={'A','"','\\','\0','\x7f',static_cast<char>(128),static_cast<char>(255),'\n'};
    const char expected[]="\t.ascii \"A\\\"\\\\\\000\\177\\200\\377\\012\"\n\t.inst 0xaf\n\t.reloc BASE+7, name,-9223372036854775808\n\t.size 18446744073709551615\n";
    {
        io::Owner file("listing.s","wb");
        if(!file)return 7;
        {
            cx::native::OutputStream out(file.get());
            auto sink=[&](const char* bytes,std::size_t count){return emit::write_data(out,bytes,count);};
            auto high=[](std::size_t)->std::size_t{return 1;};
            if(!emit::write_report(out,"\t.ascii ")||
               !cxc::support::emit_quoted_bytes(sink,listing_bytes,sizeof(listing_bytes),cxc::support::QuoteControls::assembly_octal,high)||
               !emit::write_report(out,"\n\t.inst 0x")||!emit::write_hex_word(out,0xaf)||
               !emit::write_report(out,"\n\t.reloc BASE+",7u,", name,",-9223372036854775807LL-1LL,
                                  "\n\t.size ",18446744073709551615ULL,'\n')||!emit::flush(out))return 8;
        }
        if(!file.close())return 9;
    }
    if(io::read("listing.s",data)!=io::Status::ok||data.size()!=sizeof(expected)-1||
       ::memcmp(data.data(),expected,sizeof(expected)-1))return 10;
    {
        io::Owner file("bytes.bin","rb");
        if(!file)return 11;
        {
            cx::native::OutputStream out(file.get());
            if(emit::write_report(out,"cannot overwrite")||emit::write_hex_word(out,0xff)||
               out.good()||out.status()!=cx::native::OutputStatus::io_error)return 12;
        }
        if(!file.close())return 13;
    }
    if(io::read("bytes.bin",data)!=io::Status::ok||data.size()!=sizeof(raw)||::memcmp(data.data(),raw,sizeof(raw)))return 14;
    return 42;
}

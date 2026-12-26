// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>

namespace cxc::support {
enum class QuoteControls { short_lf_cr_tab, unicode_all, assembly_octal, short_json_controls };

// One counted-byte escape core for actual CXC diagnostic JSON and
// interpretation plans. The caller chooses its existing control style
// and high-byte policy: high_width(offset) returns a verified positive
// preserved byte extent, or zero to replace exactly one invalid byte.
// Emit returns false on failure; no more data is emitted after failure.
template<class Emit,class HighWidth>
bool emit_quoted_bytes(Emit& emit,const char* data,std::size_t size,
                       QuoteControls controls,HighWidth& high_width) {
    if(!data&&size)return false;
    if(!emit("\"",1))return false;
    std::size_t run=0,i=0;
    constexpr char digits[]="0123456789abcdef";
    while(i<size) {
        const auto byte=static_cast<unsigned char>(data[i]);
        char escaped[6];std::size_t count=0;
        if(controls==QuoteControls::assembly_octal&&(byte<32||byte>=127)) {
            escaped[0]='\\';escaped[1]=static_cast<char>('0'+(byte>>6));
            escaped[2]=static_cast<char>('0'+((byte>>3)&7));
            escaped[3]=static_cast<char>('0'+(byte&7));count=4;
        } else if(byte>=0x80) {
            const std::size_t width=high_width(i);
            if(width) {
                if(width>size-i)return false;
                i+=width;continue;
            }
            escaped[0]='\\';escaped[1]='u';escaped[2]='f';escaped[3]='f';escaped[4]='f';escaped[5]='d';
            count=6;
        } else if(byte=='"'||byte=='\\') {
            escaped[0]='\\';escaped[1]=static_cast<char>(byte);count=2;
        } else if(byte<0x20) {
            escaped[0]='\\';
            const bool short_basic=(controls==QuoteControls::short_lf_cr_tab||controls==QuoteControls::short_json_controls)
                &&(byte=='\n'||byte=='\r'||byte=='\t');
            const bool short_extra=controls==QuoteControls::short_json_controls&&(byte=='\b'||byte=='\f');
            if(short_basic||short_extra) {
                escaped[1]=byte=='\n'?'n':byte=='\r'?'r':byte=='\t'?'t':byte=='\b'?'b':'f';count=2;
            } else {
                escaped[1]='u';escaped[2]='0';escaped[3]='0';
                escaped[4]=digits[byte>>4];escaped[5]=digits[byte&15];count=6;
            }
        }
        if(count) {
            if(i>run&&!emit(data+run,i-run))return false;
            if(!emit(escaped,count))return false;
            run=i+1;
        }
        ++i;
    }
    if(size>run&&!emit(data+run,size-run))return false;
    return emit("\"",1);
}
}

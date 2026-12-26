// SPDX-License-Identifier: Apache-2.0
#include "../../../src/sema/editor_json_bytes.h"
#include <cx/native_output.hpp> // test owns the borrowed read-only stream
int main(){
    const char raw[]={'a','"','\\','\b','\f','\n','\r','\t','\0','\x1f',static_cast<char>(0x80),static_cast<char>(0xff),'\x7f','z'};
    const std::string value(raw,sizeof(raw));
    const char wanted[]="\"a\\\"\\\\\\b\\f\\n\\r\\t\\u0000\\u001f\x80\xff\x7fz\"";
    std::string owned;
    if(!sema::editor_dump_detail::WriteString(owned,value)||owned!=std::string(wanted,sizeof(wanted)-1))return 1;
    auto& sink=cxc::support::byte_output::stdout_sink();
    if(!sema::editor_dump_detail::WriteString(sink,value)||!cxc::support::byte_output::write_report(sink,'\n')||!cxc::support::byte_output::flush(sink))return 2;
    // Actual shared counted quote run work: plain bytes are one run and
    // a failed sink receives no subsequent byte chunks.
    unsigned calls=0,bytes=0;
    auto counter=[&](const char*,std::size_t count){++calls;bytes+=static_cast<unsigned>(count);return true;};
    auto raw_high=[](std::size_t)->std::size_t{return 1;};
    if(!cxc::support::emit_quoted_bytes(counter,"plain",5,cxc::support::QuoteControls::short_json_controls,raw_high)||calls!=3||bytes!=7)return 3;
    unsigned attempted=0;
    auto failure=[&](const char*,std::size_t){return ++attempted!=2;};
    if(cxc::support::emit_quoted_bytes(failure,raw,sizeof(raw),cxc::support::QuoteControls::short_json_controls,raw_high)||attempted!=2)return 4;
    FILE* file=::fopen("read-only.bin","rb");if(!file)return 5;
    bool failed=false;
    {cx::native::OutputStream borrowed(file);
     if(sema::editor_dump_detail::WriteString(borrowed,value)||sema::editor_dump_detail::WriteString(borrowed,"again"))return 6;
     failed=!borrowed.good()&&borrowed.status()==cx::native::OutputStatus::io_error;}
    if(!failed||::fclose(file)!=0)return 7;
    if(!cxc::support::byte_output::write_report(sink,"EDITOR_JSON_BYTES_PASS runCalls:",calls,
       " runBytes:",bytes," failedAttempts:",attempted,'\n') ||
       !cxc::support::byte_output::flush(sink))return 8;
    return 42;
}

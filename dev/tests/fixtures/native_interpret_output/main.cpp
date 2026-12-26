// SPDX-License-Identifier: Apache-2.0
#include <cx/native_output.hpp>
#include "../../../cxc_interpret_output.h"

int main() {
    using namespace cxc::interpretation::output;
    const char raw[]={'"','\\','\n','\r','\t','\0','\1','\x1f','\x7f',static_cast<char>(0x80),static_cast<char>(0xff),'Z'};
    const std::string arg(raw,sizeof(raw));
    const char expected[]="\"\\\"\\\\\\n\\r\\t\\u0000\\u0001\\u001f\x7f\x80\xffZ\"";
    const auto owned=quote_raw(arg);
    if(owned!=std::string(expected,sizeof(expected)-1))return 1;
    if(quote_raw(std::string())!="\"\"")return 2;

    // A plain counted run (including raw high bytes) is emitted once,
    // plus quote delimiters. Failure stops all subsequent sink calls.
    const char plain[]={'a','b',static_cast<char>(0x80),'c'};
    unsigned calls=0,bytes=0;
    auto counter=[&](const char*,std::size_t count) { ++calls;bytes+=static_cast<unsigned>(count);return true; };
    auto raw_width=[](std::size_t)->std::size_t{return 1;};
    if(!cxc::support::emit_quoted_bytes(counter,plain,sizeof(plain),cxc::support::QuoteControls::short_lf_cr_tab,raw_width)
       ||calls!=3||bytes!=6)return 3;
    unsigned attempted=0;
    auto failing=[&](const char*,std::size_t){return ++attempted!=2;};
    if(cxc::support::emit_quoted_bytes(failing,raw,sizeof(raw),cxc::support::QuoteControls::short_lf_cr_tab,raw_width)
       ||attempted!=2)return 4;

    std::vector<std::string> argv;
    argv.push_back(std::string("plain"));argv.push_back(arg);
    auto& out=stdout_sink();
    const std::string source("input.cpp"),lowir("tmp/program-0.lowir");
    if(!write_plan_file(out,source,lowir,argv))return 5;
    if(!write_report(out,"count:",18446744073709551615ULL,'\n')||!out.flush().good())return 6;
    auto& err=stderr_sink();
    const std::string error("bad\0detail",10);
    if(!write_plan_error(err,error)||!err.flush().good())return 7;

    // Real read-only owned task file, borrowed stream retains its owner.
    FILE* file=::fopen("read-only.bin","rb");
    if(!file)return 8;
    bool failed=false;
    {
        cx::native::OutputStream borrowed(file);
        if(write_plan_file(borrowed,source,lowir,argv))return 9;
        if(write_raw_quote(borrowed,arg))return 10;
        failed=!borrowed.good()&&borrowed.status()==cx::native::OutputStatus::io_error;
    }
    if(!failed||::fclose(file)!=0)return 11;
    return 42;
}

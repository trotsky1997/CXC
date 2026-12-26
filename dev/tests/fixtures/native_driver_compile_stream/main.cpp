// SPDX-License-Identifier: Apache-2.0
#include <cx/native_output.hpp>
#include "support/driver_compile_stream.h"
#include <cstdio>

int main(){
    namespace bo=cxc::support::byte_output;
    using cxc::support::write_compile_stream;
    auto& out=bo::stdout_sink();
    auto& err=bo::stderr_sink();
    const char text[]={'a','"','\\','\n',static_cast<char>(0x7f),
                      static_cast<char>(0xc3),static_cast<char>(0xa9)};
    const char raw[]={'f','o','o','\0',static_cast<char>(0xff),static_cast<char>(0x80)};
    const std::string plain(text,sizeof(text)),binary(raw,sizeof(raw)),empty;
    if(!bo::write_report(out,"{\"schema\":\"cxc.compile-stream-test.v1\"")||
       !write_compile_stream(out,"stdout",plain)||
       !write_compile_stream(out,"stderr",binary)||
       !write_compile_stream(out,"empty",empty)||
       !bo::write_report(out,"}\n")||!bo::flush(out))return 1;
    if(!bo::write_report(err,"cxc: diagnostic ",-17,' ',18446744073709551615ULL,'\n')||
       !bo::flush(err))return 2;
    // The fixture owns a real task-local read-only file extent. A write
    // must fail and the actual concrete output status remain sticky.
    FILE* read_only=std::fopen("readonly.txt","rb");
    if(!read_only)return 3;
    cx::native::OutputStream failed(read_only);
    if(!failed.good()||write_compile_stream(failed,"stdout",plain)||
       failed.status()!=cx::native::OutputStatus::io_error)return 4;
    if(bo::write_report(failed,"must-not-write")||bo::flush(failed)||
       failed.status()!=cx::native::OutputStatus::io_error)return 5;
    if(std::fclose(read_only)!=0||!bo::good(out)||!bo::good(err))return 6;
    return 42;
}

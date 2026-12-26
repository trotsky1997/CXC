// SPDX-License-Identifier: Apache-2.0
#include <cx/native_output.hpp>
#include "support/byte_output.h"
int borrowed_cases() {
    using namespace cx::native;
    namespace bo=cxc::support::byte_output;
    FILE* f=::fopen("owned.bin","wb");
    if(!f)return 1;
    {
        OutputStream sink(f);
        if(!output_good(sink)||!output_write(sink,nullptr,0)||
           !output_text(sink,"B")||!bo::write_report(sink,-17,' ',42u)||!output_flush(sink))return 2;
        if(sink.status()!=OutputStatus::ok||!sink.good())return 3;
        if(output_write(sink,nullptr,1)||sink.status()!=OutputStatus::invalid_input||
           output_good(sink)||bo::write_report(sink,"untouched")||output_flush(sink))return 4;
    }
    if(::fclose(f))return 5;
    f=::fopen("owned.bin","rb");
    if(!f)return 6;
    {
        OutputStream sink(f);
        if(!output_good(sink)||bo::write_data(sink,"X",1)||
           sink.status()!=OutputStatus::io_error||output_good(sink)||
           output_write(sink,"Y",1)||output_flush(sink))return 7;
    }
    if(::fclose(f))return 8;
    return 42;
}

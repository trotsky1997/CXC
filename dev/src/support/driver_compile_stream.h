// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "byte_output.h"
#include "driver_fact_records.h"
#include "driver_base64_string.h"

namespace cxc::support {
// Exact existing compile-envelope stream field. The two known field names
// are caller-owned literals. Counted bytes preserve NUL and invalid UTF-8
// through the real existing base64 encoder.
template<class Sink>
bool write_compile_stream(Sink& sink,const char* name,const std::string& data)
{
    const bool plain=text_bytes(data);
    if(!byte_output::write_report(sink,",\"",name,"Bytes\":",data.size(),",\"",name,
                                  "Encoding\":\"",plain?"utf-8":"base64"))return false;
    if(!byte_output::write_report(sink,"\",\"",name,"\":"))return false;
    if(plain)return byte_output::write_report(sink,quoted(data));
    return byte_output::write_report(sink,'"',base64(data),'"');
}
}

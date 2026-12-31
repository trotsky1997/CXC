// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "../support/ostream_byte_output.h"
#include "../support/byte_output.h"
#include "../support/quoted_byte_runs.h"
namespace sema::editor_dump_detail {
template<class Sink>
bool WriteStringBytes(Sink& sink,const char* value,std::size_t size) {
    auto emit=[&](const char* data,std::size_t count){return cxc::support::byte_output::write_data(sink,data,count);};
    auto raw_high=[](std::size_t)->std::size_t{return 1;};
    // Exact existing editor JSON byte behavior: all five short escapes,
    // remaining controls as lowercase unicode, raw high bytes unchanged.
    return cxc::support::emit_quoted_bytes(emit,value,size,cxc::support::QuoteControls::short_json_controls,raw_high);
}
template<class Sink>
bool WriteString(Sink& sink,const std::string& value){return WriteStringBytes(sink,value.data(),value.size());}
template<class Sink>
bool WriteString(Sink& sink,const char* value){return WriteStringBytes(sink,value,std::char_traits<char>::length(value));}
}

// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "src/support/quoted_byte_runs.h"
#include <string>
#include <vector>
#if __STDC_HOSTED__
#include <iostream>
#include <limits>
#else
#include <cx/native_output.hpp>
#endif

namespace cxc::interpretation::output {
// Explicit byte sinks, not a replacement standard stream ABI. Hosted
// maintenance uses its actual ostream. Native writes through the selected
// OutputStream, and quote() uses its own real counted string owner.
inline bool write_data(std::string& sink,const char* data,std::size_t count) {
    sink.append(data,count);return true;
}
#if __STDC_HOSTED__
inline std::ostream& stdout_sink() { return std::cout; }
inline std::ostream& stderr_sink() { return std::cerr; }
inline bool good(std::ostream& sink) { return static_cast<bool>(sink); }
inline bool write_data(std::ostream& sink,const char* data,std::size_t count) {
    const auto maximum=static_cast<std::size_t>(std::numeric_limits<std::streamsize>::max());
    while(count) {
        const auto chunk=count>maximum?maximum:count;
        sink.write(data,static_cast<std::streamsize>(chunk));
        if(!sink)return false;
        data+=chunk;count-=chunk;
    }
    return good(sink);
}
inline bool write_number(std::ostream& sink,unsigned long long value) {
    sink<<value;return good(sink);
}
#else
inline cx::native::OutputStream& stdout_sink() { return cx::native::standard_output(); }
inline cx::native::OutputStream& stderr_sink() { return cx::native::standard_error(); }
inline bool good(cx::native::OutputStream& sink) { return sink.good(); }
inline bool write_data(cx::native::OutputStream& sink,const char* data,std::size_t count) {
    return sink.write(data,count).good();
}
inline bool write_number(cx::native::OutputStream& sink,unsigned long long value) {
    return sink.unsigned_decimal(value).good();
}
#endif

template<class Sink>
bool write_part(Sink& sink,const std::string& value) {
    return write_data(sink,value.data(),value.size());
}
template<class Sink>
bool write_part(Sink& sink,const char* value) {
    return write_data(sink,value,std::char_traits<char>::length(value));
}
template<class Sink>
bool write_part(Sink& sink,char value) { return write_data(sink,&value,1); }
template<class Sink>
bool write_part(Sink& sink,unsigned long long value) { return write_number(sink,value); }
template<class Sink,class... Parts>
bool write_report(Sink& sink,const Parts&... parts) {
    return (write_part(sink,parts)&&...);
}
template<class Sink>
bool write_raw_quote(Sink& sink,const std::string& value) {
    auto emit=[&](const char* data,std::size_t count) { return write_data(sink,data,count); };
    auto raw_high=[](std::size_t) -> std::size_t { return 1; };
    return support::emit_quoted_bytes(emit,value.data(),value.size(),support::QuoteControls::short_lf_cr_tab,raw_high);
}
inline std::string quote_raw(const std::string& value) {
    std::string result;
    (void)write_raw_quote(result,value);
    return result;
}
template<class Sink>
bool write_plan_error(Sink& sink,const std::string& error) {
    return write_report(sink,"Unsupported input plan: ",error,'\n');
}
template<class Sink>
bool write_plan_file(Sink& sink,const std::string& source,const std::string& lowir,
                     const std::vector<std::string>& argv) {
    if(!write_report(sink,"Source: ",source,'\n',"LowIR: ",lowir,'\n'))return false;
    for(const auto& arg:argv)
        if(!write_raw_quote(sink,arg)||!write_part(sink,'\n'))return false;
    return true;
}
}

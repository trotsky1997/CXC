// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "src/support/quoted_byte_runs.h"
#include "src/support/byte_output.h"
#include <vector>
namespace cxc::interpretation::output {
using support::byte_output::write_data;
using support::byte_output::stdout_sink;
using support::byte_output::stderr_sink;
using support::byte_output::good;
using support::byte_output::write_number;
using support::byte_output::write_part;
using support::byte_output::write_report;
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
